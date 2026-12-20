// First: it brings in winsock2.h, which must come before the windows.h the
// harness's Direct3D headers bring in (tests/loopback_server.h).
#include "../update_replay.h"  // GitHubReplay, ScopedTempFolder

#include <algorithm>
#include <climits>  // INT_MAX
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>  // std::size
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "uitest_harness.h"

#include "../db_file_sql.h"          // tests/ is not on the runner's include path
#include "../doors/analysis_off_line_door.h"
#include "../doors/background_jobs_door.h"
#include "../doors/file_check_cache_door.h"
#include "../doors/record_store_door.h"  // RecordStoreTestDoor
#include "../old_layout_fixture.h"
#include "../scratch_settings.h"
#include "../testdata_dirs.h"  // root
#include "../text_split.h"      // split_on
#include "../wait_util.h"       // kWaitCap
#include "app/config.h"
#include "core/model.h"  // kMaxEarlyFillWindowMs
#include "app/dm_report.h"  // why_not_comparable
#include "app/html_page.h"  // kNothingMatches
#include "app/report.h"  // timing_step_text
#include "app/user_messages.h"  // old_library_set_aside_notice, library_scan_blocked_notice
#include "core/error_kind.h"
#include "imgui_internal.h"
#include "parse/song.h"  // strip_rich_tags, difficulty_name
#include "render/overlay_layout.h"  // ellipsize, the one cutting rule
#include "ui/app_shell.h"  // remember_library_share
#include "ui/app_state.h"
#include "ui/column_widths.h"
#include "ui/details_view.h"  // kMinLibraryW
#include "ui/fonts.h"  // px(), g_ui_scale
#include "ui/imgui_setup.h"  // scaled_style
#include "ui/theme.h"  // begin_disabled_checkbox, kBorderColor
#include "ui/library_jobs.h"  // ScanProgress, StoreOpenProgress
#include "ui/library_model.h"
#include "ui/library_parts.h"  // analyze_shown_label
#include "ui/preview_controller.h"
#include "ui/report_window.h"  // path_report_input
#include "ui/text_role.h"  // text_size, TextRole
#include "store/record_store.h"
#include "store/upgrade_files.h"  // set_aside_path, with_side_files
#include "ui/widgets.h"  // widest_digits, button_slot_width
#include "../scoped_hook.h"
#include "../update_reply.h"
#include "core/app_version.h"
#include "core/winstr.h"  // read_file_text, join_folder, same_folder
#include "net/http.h"     // set_fetcher, set_downloader, http_get
#include "ui/update_job.h"

#include <array>
#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <share.h>  // _SH_DENYRW
#include <stdexcept>
#include <thread>

namespace uitest {

using hydra::ui::BackgroundJobsTestDoor;
using hydra::ui::JobKind;

// Defined in uitest_batch_reports.cpp.
bool batch_search(ImGuiTestContext* ctx, const std::string& search);
void dismiss_done(ImGuiTestContext* ctx);
void start_library_batch(ImGuiTestContext* ctx);

namespace {

namespace fs = std::filesystem;

void test_scan(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    IM_CHECK_NO_RET(h.app->library.rows().empty());
    if (ctx->IsError()) return;
    scan_library(ctx);
    if (ctx->IsError()) return;
    // The first row's title is drawn in the table.
    const std::string& title = h.app->library_row_at(0).title;
    IM_CHECK_NO_RET(visible_text(h).find(title) != std::string::npos);
    // The scan flipped the button to its rescan label and persisted that.
    IM_CHECK_NO_RET(h.app->settings.is_rescan);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemInfo("Scan library").ID != 0);
}

// One chart in two folders is two rows (row_key). One corpus chart is copied
// to scratch twice, beside a second chart, and the three are scanned. A click
// on the second copy's row selects that copy, not the first one the store
// lists, and the batch's entries come back in table order, leaving out a row
// the store no longer lists.
void test_library_twin_rows(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const fs::path tier = fs::u8path(corpus::root()) / "common" / "IB24" / "T1";
    const fs::path songs = fs::u8path(h.temp_dir) / "twin_rows";
    fs::remove_all(songs);
    fs::create_directories(songs);
    const fs::path twin = tier / "Allister - Overrated";
    fs::copy(twin, songs / "a", fs::copy_options::recursive);
    fs::copy(twin, songs / "b", fs::copy_options::recursive);
    fs::copy(tier / "Hawthorne Heights - Saying Sorry", songs / "other",
             fs::copy_options::recursive);
    h.app->settings.chartfolders = {songs.u8string()};
    scan_library(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_EQ_NO_RET(h.app->library_shown_count(), size_t{3});
    if (h.app->library_shown_count() != 3) return;

    // The chart two rows share, and its copies in the order a click picks from.
    hydra::store::ChartHash twin_md5;
    for (size_t i = 0; i < 3; ++i)
        for (size_t j = i + 1; j < 3; ++j)
            if (h.app->library_row_at(i).entry.md5 == h.app->library_row_at(j).entry.md5)
                twin_md5 = h.app->library_row_at(i).entry.md5;
    IM_CHECK_NO_RET(!twin_md5.empty());
    const std::vector<hydra::store::ChartLibraryEntry> copies =
        h.app->store->list_chart_library_copies(twin_md5);
    IM_CHECK_EQ_NO_RET(copies.size(), size_t{2});
    if (copies.size() != 2) return;
    IM_CHECK_NO_RET(copies[0].notespath != copies[1].notespath);

    std::optional<size_t> second_row;
    for (size_t i = 0; i < 3; ++i)
        if (h.app->library_row_at(i).entry.notespath == copies[1].notespath) second_row = i;
    IM_CHECK_NO_RET(second_row.has_value());
    if (!second_row) return;
    h.app->select(h.app->library_row_at(*second_row).entry, hydra::ui::SelectionSource::Click);
    IM_CHECK_NO_RET(h.app->open_song_entry() && h.app->open_song_entry()->notespath == copies[1].notespath);
    h.app->close_details();

    // Table order, not the store's (which lists by name): titles descending.
    // No frame runs between these calls, so the table's own sort can't step in.
    h.app->library.set_sort(hydra::ui::LibrarySort::Title, false);
    auto paths_of = [](const std::vector<hydra::store::ChartLibraryEntry>& entries) {
        std::vector<std::string> out;
        for (const hydra::store::ChartLibraryEntry& e : entries) out.push_back(e.notespath);
        return out;
    };
    auto table_paths = [&h](const std::string& leave_out) {
        std::vector<std::string> out;
        for (size_t i = 0; i < h.app->library_shown_count(); ++i)
            if (h.app->library_row_at(i).entry.notespath != leave_out)
                out.push_back(h.app->library_row_at(i).entry.notespath);
        return out;
    };
    const std::vector<hydra::store::ChartLibraryEntry> listed = h.app->store->list_chart_library(0, 10);
    IM_CHECK_EQ_NO_RET(listed.size(), size_t{3});
    std::vector<std::string> matched = paths_of(h.app->library_matches());
    IM_CHECK_NO_RET(matched == table_paths(""));
    // The two orders differ here, so a batch that kept the store's would fail.
    IM_CHECK_NO_RET(matched != paths_of(listed));

    // The store drops the first copy; the rows are not reloaded yet.
    std::vector<hydra::store::ChartLibraryEntry> kept;
    for (const hydra::store::ChartLibraryEntry& e : listed)
        if (e.notespath != copies[0].notespath) kept.push_back(e);
    IM_CHECK_EQ_NO_RET(kept.size(), size_t{2});
    hydra::store::RecordStoreTestDoor::rebuild_chart_library(*h.app->store, kept);
    IM_CHECK_EQ_NO_RET(h.app->library_shown_count(), size_t{3});
    matched = paths_of(h.app->library_matches());
    IM_CHECK_NO_RET(matched == table_paths(copies[0].notespath));
    h.app->library.set_sort(hydra::ui::LibrarySort::Title, true);
}

// The chart mode a reading with Pro Drums on is filed under in Clone Hero,
// the game these tests open, as its owner app::chartmode_key spells it.
std::string drums_key(hydra::Difficulty difficulty, bool bass2x, bool noteshuffle = false) {
    hydra::ChartReading reading;
    reading.difficulty = difficulty;
    reading.prodrums = true;
    reading.bass2x = bass2x;
    reading.noteshuffle = noteshuffle;
    return hydra::app::chartmode_key(reading, hydra::kCloneHeroRules);
}

// The settings panel's difficulty dropdown: it drives the chartmode
// everything else is keyed by. 2x Bass stays live at every difficulty (D20)
// and is part of the key there too.
void test_difficulty(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;

    IM_CHECK_NO_RET(h.app->settings.view_bass2x);  // the default the test relies on
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET((ctx->ItemInfo("**/##bass2x").ItemFlags & ImGuiItemFlags_Disabled) == 0);

    if (ctx->IsError()) return;
    settings_combo_pick(ctx, "##prodrums", "##difficulty", "Hard");
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.view_difficulty == "Hard"; }, 5));
    IM_CHECK_STR_EQ_NO_RET(hydra::app::Settings::load_file(h.ini_path).view_difficulty.c_str(),
                    "Hard");
    IM_CHECK_EQ_NO_RET(h.app->settings.chartmode_key(), drums_key(hydra::Difficulty::Hard, true));

    // Live at Hard: unticking it changes Hard's key, and ticking it restores it.
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET((ctx->ItemInfo("**/##bass2x").ItemFlags & ImGuiItemFlags_Disabled) == 0);
    IM_CHECK_NO_RET(h.app->settings.effective_bass2x());
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##bass2x");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !h.app->settings.view_bass2x; }, 5));
    IM_CHECK_EQ_NO_RET(h.app->settings.chartmode_key(), drums_key(hydra::Difficulty::Hard, false));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##bass2x");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.view_bass2x; }, 5));

    // Back on Expert the box still carries the user's own setting. (Checked
    // here rather than at the end of the test: the details modal opened below
    // has no close button the harness can address.)
    if (ctx->IsError()) return;
    settings_combo_pick(ctx, "##prodrums", "##difficulty", "Expert");
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.view_difficulty == "Expert"; }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET((ctx->ItemInfo("**/##bass2x").ItemFlags & ImGuiItemFlags_Disabled) == 0);
    IM_CHECK_NO_RET(h.app->settings.effective_bass2x());
    IM_CHECK_EQ_NO_RET(h.app->settings.chartmode_key(), drums_key(hydra::Difficulty::Expert, true));

    if (ctx->IsError()) return;
    settings_combo_pick(ctx, "##prodrums", "##difficulty", "Hard");
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.view_difficulty == "Hard"; }, 5));

    // Narrow to a chart that actually has a [HardDrums] section, so the
    // analysis below has notes to work with.
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "Pokemon Theme");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->search == "Pokemon Theme"; }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->library_shown_count() > 0; }, 5));
    if (ctx->IsError()) return;
    open_details(ctx, 0);
    if (ctx->IsError()) return;
    // The settings, not the song panel, name the difficulty now.
    IM_CHECK_EQ_NO_RET(h.app->settings.chartmode_key(), drums_key(hydra::Difficulty::Hard, true));

    // The click analyzed it under Hard (D87 item 1). The Hard record is filed
    // under the Hard chartmode, so the library row now reads Ready under it.
    if (ctx->IsError()) return;
    std::string best;
    if (!wait_best_path_shown(ctx, best)) return;

    // The Preview follows the selected difficulty: Hard's notes must load,
    // with no "Preview failed".
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Preview");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->preview && h.app->preview->active(); }, 10));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !h.app->preview->loading(); }, 120));
    IM_CHECK_STR_EQ_NO_RET(h.app->preview->error().c_str(), "");
}

// The settings panel's "Note Shuffle" box: off by default, ticking it saves
// the INI and moves the chart mode to the shuffled one (app::chartmode_key),
// and the dmleaderboards Compare button greys out with the refusal
// dm_report::why_not_comparable gives as its tooltip. Unticking puts both back.
void test_note_shuffle_switch(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    auto compare_disabled = [&] {
        return (ctx->ItemInfo("//Hydra/Compare with dmleaderboards...").ItemFlags &
                ImGuiItemFlags_Disabled) != 0;
    };
    const std::string plain_key = drums_key(hydra::Difficulty::Expert, true);
    const std::string shuffled_key = drums_key(hydra::Difficulty::Expert, true, true);
    // The tick must change the key, or the checks below prove nothing.
    IM_CHECK_NO_RET(shuffled_key != plain_key);

    IM_CHECK_NO_RET(!h.app->settings.view_noteshuffle);
    IM_CHECK_EQ_NO_RET(h.app->settings.chartmode_key(), plain_key);
    IM_CHECK_NO_RET(hydra::app::dm_report::why_not_comparable(h.app->settings).empty());
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!compare_disabled());

    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET((ctx->ItemInfo("**/##noteshuffle").ItemFlags & ImGuiItemFlags_Disabled) == 0);
    if (ctx->IsError()) return;
    ctx->ItemCheck("**/##noteshuffle");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.view_noteshuffle; }, 5));
    IM_CHECK_NO_RET(hydra::app::Settings::load_file(h.ini_path).view_noteshuffle);
    IM_CHECK_EQ_NO_RET(h.app->settings.chartmode_key(), shuffled_key);
    // The board refuses now, and only because of Note Shuffle: the same
    // settings unshuffled compare.
    const std::string refused = hydra::app::dm_report::why_not_comparable(h.app->settings);
    IM_CHECK_NO_RET(!refused.empty());
    hydra::app::Settings unshuffled = h.app->settings;
    unshuffled.view_noteshuffle = false;
    IM_CHECK_NO_RET(hydra::app::dm_report::why_not_comparable(unshuffled).empty());

    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, compare_disabled, 5));
    // The tooltip shows on a disabled button too, after the hover delay.
    if (ctx->IsError()) return;
    ctx->MouseMove("Compare with dmleaderboards...", ImGuiTestOpFlags_NoCheckHoveredId);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return visible_text(h).find(refused) != std::string::npos; },
                        5));

    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemUncheck("**/##noteshuffle");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !h.app->settings.view_noteshuffle; }, 5));
    IM_CHECK_NO_RET(!hydra::app::Settings::load_file(h.ini_path).view_noteshuffle);
    IM_CHECK_EQ_NO_RET(h.app->settings.chartmode_key(), plain_key);
    // The column folds again, as the test found it.
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !compare_disabled(); }, 5));
}

// Whether the settings button reads its owner's label for `s`
// (settings_button_label, unlocked).
bool button_reads(Harness& h, const hydra::app::Settings& s) {
    return on_screen(h, hydra::ui::detail::settings_button_label(s, false));
}

// A fresh app with every analysis setting at its default, the settings button
// reading so. The scratch INI keeps a smaller score range; this puts the
// default one back.
void reset_app_at_default_settings(ImGuiTestContext* ctx, Harness& h) {
    reset_app(h);
    // The open's scan saves the settings when it ends, so it ends first.
    IM_CHECK(wait_until(ctx, [&] { return !jobs_busy(h); }, 60));
    h.app->settings.depth_value = hydra::app::Settings{}.depth_value;
    h.app->commit_settings();
    IM_CHECK_NO_RET(hydra::ui::detail::settings_at_defaults(h.app->settings));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return button_reads(h, h.app->settings); }, 5));
}

// The settings button (settings summary button handoff, 2026-10-09): it
// reads "defaults" with every setting at its default, its label follows a
// ticked box, and the panel stays open after the tick.
void test_settings_button(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app_at_default_settings(ctx, h);
    const hydra::app::Settings at_defaults = h.app->settings;
    hydra::app::Settings shuffled = at_defaults;
    shuffled.view_noteshuffle = true;
    // The tick must change the words, or the wait below proves nothing.
    IM_CHECK_NO_RET(hydra::ui::detail::settings_button_label(shuffled, false) !=
             hydra::ui::detail::settings_button_label(at_defaults, false));

    if (ctx->IsError()) return;
    ImGuiWindow* panel = open_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemCheck("**/##noteshuffle");
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return h.app->settings.view_noteshuffle && button_reads(h, shuffled);
    }, 5));
    // Ticking a box leaves the column open and drawn.
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->library_ui.settings_column_open);
    IM_CHECK_NO_RET(settings_column(ctx) == panel);
    if (ctx->IsError()) return;
    ctx->ItemUncheck("**/##noteshuffle");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return button_reads(h, at_defaults); }, 5));
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
}

// Two of the vendored test engine's Hydra patches (THIRD_PARTY_NOTICES.txt
// lists them): a "//$FOCUSED/**/" ref finds an item in the focused popup, and
// a wildcard check that finds nothing leaves later wildcard refs able to find
// items that cannot be ticked, such as a button. The focused popup is the
// column's Difficulty list; its item is the one settings_combo_pick reaches
// by the list window's own name.
void test_engine_wildcard_patches(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app_at_default_settings(ctx, h);
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemClick(settings_control(ctx, "##prodrums", "##difficulty"));
    ImGuiWindow* list = ctx->GetWindowByRef("//$FOCUSED");
    IM_CHECK_NO_RET(list != nullptr && (list->Flags & ImGuiWindowFlags_Popup) != 0);
    if (ctx->IsError()) return;
    const ImGuiID hard = ctx->ItemInfo((std::string("//") + list->Name + "/**/Hard").c_str()).ID;
    IM_CHECK_NO_RET(hard != 0);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemInfo("//$FOCUSED/**/Hard", ImGuiTestOpFlags_NoError).ID == hard);
    if (ctx->IsError()) return;
    // Picking the setting it already has closes the list and changes nothing.
    ctx->ItemClick((std::string("//") + list->Name + "/**/" +
                    hydra::difficulty_name(h.app->settings.difficulty()))
                       .c_str());
    IM_CHECK_NO_RET(wait_until(ctx, [] {
        return !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    }, 5));
    ctx->SetRef(settings_column(ctx));

    if (ctx->IsError()) return;
    ctx->ItemCheck("**/###nosuchitem", ImGuiTestOpFlags_NoError);
    IM_CHECK_NO_RET(ctx->ItemInfo("//Hydra/**/###analysissettings", ImGuiTestOpFlags_NoError).ID != 0);
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
}

// "Reset to defaults" in the settings panel: greyed out at the defaults; after
// three changes one click puts all three back, saves the INI, keeps the folders, and
// leaves the panel open with the button greyed again. While the column is
// open the button is as wide as the column and cuts a longer label, with the
// whole label in its tooltip (render_settings_button), so the changed label
// is read with the mouse on the button.
void test_settings_reset(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app_at_default_settings(ctx, h);
    auto reset_off = [&] {
        return (ctx->ItemInfo("**/Reset to defaults").ItemFlags & ImGuiItemFlags_Disabled) != 0;
    };
    const std::vector<std::string> folders = h.app->settings.chartfolders;
    const hydra::app::Settings at_defaults = h.app->settings;
    // The three changes the clicks below make.
    hydra::app::Settings changed = at_defaults;
    changed.view_prodrums = false;
    changed.sp_cap = 5;
    changed.early_fill_window_ms = 85;
    IM_CHECK_EQ_NO_RET(changed.analysis_changes().size(), size_t{3});

    if (ctx->IsError()) return;
    ImGuiWindow* panel = open_settings_panel(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(reset_off());
    if (ctx->IsError()) return;
    ctx->ItemUncheck("**/##prodrums");
    ctx->ItemInputValue("**/##spcap", changed.sp_cap);
    ctx->ItemInputValue("**/##earlyfillwindow", changed.early_fill_window_ms);
    ctx->MouseMove("//Hydra/###analysissettings");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return button_reads(h, changed); }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!reset_off());

    if (ctx->IsError()) return;
    ctx->ItemClick("**/Reset to defaults");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return button_reads(h, at_defaults); }, 5));
    const hydra::app::Settings defaults;
    IM_CHECK_NO_RET(h.app->settings.view_prodrums);
    IM_CHECK_NO_RET(h.app->settings.sp_cap == hydra::kCloneHeroSpCap);
    IM_CHECK_NO_RET(h.app->settings.early_fill_window_ms == defaults.early_fill_window_ms);
    IM_CHECK_NO_RET(h.app->settings.chartfolders == folders);
    const hydra::app::Settings saved = hydra::app::Settings::load_file(h.ini_path);
    IM_CHECK_NO_RET(saved.view_prodrums);
    IM_CHECK_NO_RET(saved.sp_cap == hydra::kCloneHeroSpCap);
    IM_CHECK_NO_RET(saved.early_fill_window_ms == defaults.early_fill_window_ms);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->library_ui.settings_column_open && settings_column(ctx) == panel);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(reset_off());
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
}

// The panel's "Safe paths" row (Safe paths plan, S3 checks A, B and D): the
// box is there and ticked on a fresh settings file; unticking it puts the
// switch's phrase in the settings button and the Reset tooltip, and Reset
// ticks it again; it and the Path limit's checkbox and number move apart.
void test_settings_safe_paths(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app_at_default_settings(ctx, h);
    using hydra::ui::detail::kSafePathsName;
    const hydra::app::Settings at_defaults = h.app->settings;
    // A: on on a fresh settings file.
    IM_CHECK_NO_RET(at_defaults.safe_paths);
    IM_CHECK_NO_RET(hydra::app::Settings::load_file(h.ini_path).safe_paths);

    if (ctx->IsError()) return;
    ImGuiWindow* panel = open_settings_panel(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(on_screen(h, kSafePathsName));
    if (ctx->IsError()) return;
    const ImGuiTestItemInfo box = ctx->ItemInfo("**/##safepaths");
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET((box.ItemFlags & ImGuiItemFlags_Disabled) == 0);
    IM_CHECK_NO_RET((box.StatusFlags & ImGuiItemStatusFlags_Checked) != 0);

    // B and D: the untick names the switch, and leaves the Path limit alone.
    hydra::app::Settings unsafe = at_defaults;
    unsafe.safe_paths = false;
    IM_CHECK_NO_RET(!button_reads(h, unsafe));  // the untick must change the words
    if (ctx->IsError()) return;
    ctx->ItemUncheck("**/##safepaths");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !h.app->settings.safe_paths && button_reads(h, unsafe); }, 5));
    IM_CHECK_NO_RET(hydra::ui::detail::settings_button_label(h.app->settings, false).find(kSafePathsName) !=
             std::string::npos);
    IM_CHECK_NO_RET(hydra::ui::detail::reset_settings_tooltip(h.app->settings, false).find(kSafePathsName) !=
             std::string::npos);
    IM_CHECK_NO_RET(h.app->settings.mslimit_enabled == at_defaults.mslimit_enabled);
    IM_CHECK_NO_RET(h.app->settings.mslimit_value == at_defaults.mslimit_value);
    IM_CHECK_NO_RET(!hydra::app::Settings::load_file(h.ini_path).safe_paths);

    // D, the other way round: the Path limit's checkbox leaves the switch off.
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##mslimit");
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return h.app->settings.mslimit_enabled != at_defaults.mslimit_enabled;
    }, 5));
    IM_CHECK_NO_RET(!h.app->settings.safe_paths);
    IM_CHECK_NO_RET(h.app->settings.mslimit_value == at_defaults.mslimit_value);

    // B: Reset ticks it again.
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Reset to defaults");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return button_reads(h, at_defaults); }, 5));
    IM_CHECK_NO_RET(h.app->settings.safe_paths);
    IM_CHECK_NO_RET(h.app->settings.mslimit_enabled == at_defaults.mslimit_enabled);
    IM_CHECK_NO_RET(hydra::app::Settings::load_file(h.ini_path).safe_paths);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->library_ui.settings_column_open && settings_column(ctx) == panel);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET((ctx->ItemInfo("**/##safepaths").StatusFlags & ImGuiItemStatusFlags_Checked) != 0);
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
}

// The settings form's columns, as the brief for the grid numbers them from
// 1: the checkbox (1), the (?) (3), the control (4) and the unit (5), here
// from 0.
constexpr int kFormOnOffColumn = 0;
constexpr int kFormHelpColumn = 2;
constexpr int kFormControlColumn = 3;
constexpr int kFormUnitColumn = 4;
constexpr int kFormColumnCount = 5;

// The middle of the (?) on a settings row, across: the (?) has no ID to find
// it by, and it starts its row's cell in the form's (?) column, wherever the
// grid puts that column. Zero, after a failed check, when the open panel
// does not draw the form as one table.
float settings_help_marker_x(ImGuiTestContext* ctx) {
    const std::vector<ImGuiTable*> tables = settings_form_tables(ctx);
    IM_CHECK_RETV(tables.size() == 1, 0.0f);
    const ImGuiTable* form = tables.front();
    IM_CHECK_RETV(form->ColumnsCount == kFormColumnCount, 0.0f);
    return form->Columns[kFormHelpColumn].WorkMinX + ImGui::CalcTextSize("(?)").x * 0.5f;
}

// The panel's "Early fill window" row: its (?) shows the help text, whose top
// edge is the timing step as the reports print it; the box moves the setting
// and the button's label; a value outside the key table's range lands on its
// nearest edge (Settings::clamp).
void test_settings_early_fill(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app_at_default_settings(ctx, h);
    const std::string help = hydra::ui::detail::early_fill_window_help_text();
    IM_CHECK_NO_RET(help.find(hydra::app::report::timing_step_text() + " ms is the most it allows") !=
             std::string::npos);

    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(on_screen(h, hydra::ui::detail::kEarlyFillWindowName));
    if (ctx->IsError()) return;
    const ImGuiTestItemInfo box = ctx->ItemInfo("**/##earlyfillwindow");
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET((box.ItemFlags & ImGuiItemFlags_Disabled) == 0);

    // The row's (?) sits on the box's line, in the form's (?) column.
    const float marker_x = settings_help_marker_x(ctx);
    if (ctx->IsError()) return;
    ctx->MouseMoveToPos(ImVec2(marker_x, box.RectFull.GetCenter().y));
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, help); }, 5));

    // The range's ends, from the key table's bounds (config.cpp, 0 to
    // kMaxEarlyFillWindowMs); the button's label for each comes from its owner.
    const int top = hydra::kMaxEarlyFillWindowMs;
    hydra::app::Settings at_top = h.app->settings;
    at_top.early_fill_window_ms = top;
    hydra::app::Settings at_zero = h.app->settings;
    at_zero.early_fill_window_ms = 0;
    // The default sits inside the range, so each wait below sees a change.
    IM_CHECK_NO_RET(!button_reads(h, at_top) && !button_reads(h, at_zero));
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##earlyfillwindow", top);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return button_reads(h, at_top); }, 5));
    IM_CHECK_NO_RET(h.app->settings.early_fill_window_ms == top);

    // Below the range first, so the value above it has something to move from.
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##earlyfillwindow", -5);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.early_fill_window_ms == 0; }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return button_reads(h, at_zero); }, 5));
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##earlyfillwindow", top + 100);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.early_fill_window_ms == top; }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return button_reads(h, at_top); }, 5));
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    h.app->flush_settings();
    IM_CHECK_NO_RET(hydra::app::Settings::load_file(h.ini_path).early_fill_window_ms == top);
}

// The panel's 1.0 row reads the words the user chose for it: "1.0 rules. the
// tooltip can contain a short description of what that means, two sentences
// maximum." (session 2a1bdb5f-07b8-4376-b5fa-5840198f63fa). So the row's name
// is "1.0 rules", its (?) shows the help text, and ticking the box makes the
// settings button read "1.0 rules". The help text's two-sentence limit is
// checked in tests/test_batch_text.cpp.
void test_settings_legacy_fills_text(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app_at_default_settings(ctx, h);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(h.app->settings.fill_rule == hydra::FillDeadlineRule::Ch11);
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(on_screen(h, "1.0 rules"));
    if (ctx->IsError()) return;
    const ImGuiTestItemInfo box = ctx->ItemInfo("**/##legacyfills");
    if (ctx->IsError()) return;

    // The (?) sits in the form's (?) column, as on the early fill window's row.
    const float marker_x = settings_help_marker_x(ctx);
    if (ctx->IsError()) return;
    ctx->MouseMoveToPos(ImVec2(marker_x, box.RectFull.GetCenter().y));
    const std::string help = hydra::ui::detail::legacy_fills_help_text();
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, help); }, 5));
    if (ctx->IsError()) return;

    ctx->ItemCheck("**/##legacyfills");
    IM_CHECK_NO_RET(wait_until(
        ctx, [&] { return h.app->settings.fill_rule == hydra::FillDeadlineRule::Ch10; }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return on_screen(h, "Analysis settings: 1.0 rules");
    }, 5));
    if (ctx->IsError()) return;
    ctx->ItemUncheck("**/##legacyfills");
    IM_CHECK_NO_RET(wait_until(
        ctx, [&] { return h.app->settings.fill_rule == hydra::FillDeadlineRule::Ch11; }, 5));
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
}

// The panel's "Song speed" box keys a result like the early-fill window: set
// to 150 by its label, the settings button reads "Analysis settings: Song
// speed 150%", and the open song is analyzed again at 150% and saved beside
// its 100% result. A value outside the key table's range lands on its nearest
// edge (Settings::clamp, kMinSpeedPercent and kMaxSpeedPercent).
void test_settings_song_speed(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app_at_default_settings(ctx, h);
    IM_CHECK_NO_RET(h.app->settings.speed_percent == hydra::kNormalSpeedPercent);

    // Past either end of the range, the box lands on that end. No song is
    // open yet, so neither end starts an analysis.
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##songspeed", hydra::kMaxSpeedPercent + 100);
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return h.app->settings.speed_percent == hydra::kMaxSpeedPercent;
    }, 5));
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##songspeed", hydra::kMinSpeedPercent - 5);
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return h.app->settings.speed_percent == hydra::kMinSpeedPercent;
    }, 5));
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##songspeed", hydra::kNormalSpeedPercent);
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return hydra::ui::detail::settings_at_defaults(h.app->settings);
    }, 5));
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    if (ctx->IsError()) return;

    scan_library(ctx);
    if (ctx->IsError()) return;
    open_details(ctx, 0);
    if (ctx->IsError()) return;
    wait_song_analyzed(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(h.app->viewed.record->speed_percent == hydra::kNormalSpeedPercent);
    IM_CHECK_NO_RET(hydra::store::RecordStoreTestDoor::record_count(*h.app->store) == 1);

    const int speed = 150;
    hydra::app::Settings faster = h.app->settings;
    faster.speed_percent = speed;
    IM_CHECK_STR_EQ_NO_RET(hydra::ui::detail::settings_button_label(faster, false).c_str(),
                    "Analysis settings: Song speed 150%");
    // Nothing is filed at the new key yet, so the open song has to ask for it.
    const hydra::store::ChartHash md5 = h.app->library_row_at(0).entry.md5;
    IM_CHECK_NO_RET(h.app->store->lookup_one(md5, faster.profile()).status ==
             hydra::store::RecordStatus::NotAnalyzed);

    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(on_screen(h, hydra::ui::detail::kSongSpeedName));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET((ctx->ItemInfo("**/##songspeed").ItemFlags & ImGuiItemFlags_Disabled) == 0);
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##songspeed", speed);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.speed_percent == speed; }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return button_reads(h, faster); }, 5));
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    if (ctx->IsError()) return;

    wait_song_analyzed(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(h.app->viewed.record->speed_percent == speed);
    IM_CHECK_NO_RET(h.app->store->lookup_one(md5, h.app->settings.profile()).status ==
             hydra::store::RecordStatus::Ready);
    // The 100% result is still there.
    IM_CHECK_NO_RET(hydra::store::RecordStoreTestDoor::record_count(*h.app->store) == 2);
    h.app->flush_settings();
    IM_CHECK_NO_RET(hydra::app::Settings::load_file(h.ini_path).speed_percent == speed);
}

// A bad hydra_rules.ini: the app still opens and scans, the error naming the
// key stays on screen, Analyze library is disabled, and a click analyzes
// nothing: the song's row stays Not analyzed (D87 item 9).
void test_rules_error(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    // The one bad line the scratch hydra_rules.ini holds, and the key it sets.
    const std::string key = "max_tied_paths";
    reset_app(h, key + " = 0\n");
    IM_CHECK_NO_RET(!h.app->analysis_off_lines().empty());
    IM_CHECK_NO_RET(h.app->rules_error.find(key) != std::string::npos);
    // One line on screen: the rules file's sentence and the loader's error.
    const std::vector<hydra::ui::AnalysisOffLine> lines = h.app->analysis_off_lines();
    IM_CHECK_EQ_NO_RET(lines.size(), size_t{1});
    if (lines.size() != 1) return;
    using hydra::ui::AnalysisOffLineTestDoor;
    IM_CHECK_STR_EQ_NO_RET(AnalysisOffLineTestDoor::sentence(lines[0]).c_str(),
                           hydra::app::kAnalysisOffSentence);
    IM_CHECK_NO_RET(AnalysisOffLineTestDoor::error(lines[0]) == h.app->rules_error);
    if (ctx->IsError()) return;
    scan_library(ctx);
    if (ctx->IsError()) return;

    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return visible_text(h).find(hydra::app::kAnalysisOffSentence) != std::string::npos;
    }, 5));
    IM_CHECK_NO_RET(visible_text(h).find(h.app->rules_error) != std::string::npos);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET((ctx->ItemInfo("Analyze library...").ItemFlags & ImGuiItemFlags_Disabled) != 0);

    if (ctx->IsError()) return;
    open_details(ctx, 0);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return h.app->viewed.state == hydra::ui::ViewedSong::State::AnalysisOff;
    }, 60));
    IM_CHECK_NO_RET(!h.app->viewed.record.has_value());
    IM_CHECK_NO_RET(h.app->library_row_at(0).status == hydra::store::RecordStatus::NotAnalyzed);
    // The state refuses as well: a batch starts nothing.
    h.app->start_batch(false);
    IM_CHECK_NO_RET(!BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Batch));
}

// A bad hydra_settings.ini: the app opens on its defaults, its sentence and
// the error naming the key stay under the toolbar, Analyze library is
// disabled, and an edit in the Analysis settings panel leaves the file's bytes
// as they were (D276 item 1).
void test_settings_error(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    // The one bad line: a yes/no key given a word the loader refuses.
    const std::string key = "view_prodrums";
    const std::string word = "yes";
    const std::string bad = key + "=" + word + "\n";
    reset_app(h, "", true, bad);
    IM_CHECK_NO_RET(!h.app->analysis_off_lines().empty());
    // The loader's error names the key and the word it refused.
    IM_CHECK_NO_RET(h.app->settings_error.find(key) != std::string::npos);
    IM_CHECK_NO_RET(h.app->settings_error.find(word) != std::string::npos);

    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return visible_text(h).find(hydra::app::settings_off_sentence()) != std::string::npos;
    }, 5));
    IM_CHECK_NO_RET(visible_text(h).find(h.app->settings_error) != std::string::npos);
    IM_CHECK_NO_RET(!h.app->can_analyze());
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    IM_CHECK_NO_RET((ctx->ItemInfo("Analyze library...").ItemFlags & ImGuiItemFlags_Disabled) != 0);

    const bool prodrums_before = h.app->settings.view_prodrums;
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##prodrums");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.view_prodrums != prodrums_before; }, 5));
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    h.app->flush_settings();
    IM_CHECK_NO_RET(hydra::read_file_text(h.ini_path) == bad);
}

// The library view's own state belongs to the AppState, so the next test's
// fresh app never shows the last test's search text.
void test_library_state_per_app(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    const size_t all = h.app->library_shown_count();
    ctx->SetRef("//Hydra");
    ctx->ItemInputValue("**/##search", "zzqx");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->search == "zzqx"; }, 5));
    // The search narrowed the table, so a leftover one would show.
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->library_shown_count() < all; }, 5));

    // A fresh app: the box starts empty. ImGui's text log shows an input
    // box's contents, so leftover text would be on screen.
    reset_app(h);
    if (ctx->IsError()) return;
    scan_library(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(h.app->search.empty());
    IM_CHECK_EQ_NO_RET(h.app->library_shown_count(), all);
    IM_CHECK_NO_RET(visible_text(h).find("zzqx") == std::string::npos);
}

// The View row and the library's own controls: Pro Drums, backing out of
// "Analyze library...", and removing a song folder.
void test_view_settings(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    // Pro Drums off is a different chart mode: persisted at once.
    IM_CHECK_NO_RET(h.app->settings.view_prodrums);
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##prodrums");
    IM_CHECK_NO_RET(!h.app->settings.view_prodrums);
    IM_CHECK_NO_RET(!hydra::app::Settings::load_file(h.ini_path).view_prodrums);
    // Expert with 2x Bass, as the scratch settings start, but Pro Drums off.
    hydra::ChartReading plain_drums;
    plain_drums.difficulty = hydra::Difficulty::Expert;
    plain_drums.prodrums = false;
    plain_drums.bass2x = true;
    plain_drums.noteshuffle = false;
    IM_CHECK_EQ_NO_RET(h.app->settings.chartmode_key(),
                hydra::app::chartmode_key(plain_drums, hydra::kCloneHeroRules));
    IM_CHECK_NO_RET(h.app->settings.chartmode_key() != drums_key(hydra::Difficulty::Expert, true));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##prodrums");
    IM_CHECK_NO_RET(h.app->settings.view_prodrums);
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    if (ctx->IsError()) return;

    // "Analyze library..." asks first; Cancel starts nothing.
    ctx->ItemClick("Analyze library...");
    ctx->SetRef("//Analyze library");
    // The confirm asks its owner's question for the plan it counted.
    IM_CHECK_NO_RET(h.app->batch_confirm_pending);
    IM_CHECK_NO_RET(on_screen(h, h.app->batch_question(h.app->batch_redo)));
    if (ctx->IsError()) return;
    ctx->ItemClick("Cancel");
    ctx->Yield(2);
    IM_CHECK_NO_RET(!BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Batch));
    IM_CHECK_NO_RET(!h.app->batch_confirm_pending);

    // Removing a song folder goes through a confirm. Cancel keeps it;
    // Remove drops it, persists that, and turns the scan button off.
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    IM_CHECK_EQ_NO_RET(h.app->settings.chartfolders.size(), (size_t)1);
    if (ctx->IsError()) return;
    ctx->ItemClick("Manage folders... (1)");
    ctx->SetRef("//Song folders");
    ctx->ItemClick("**/X");
    ctx->SetRef("//Remove folder?");
    ctx->ItemClick("Cancel");
    ctx->Yield(2);
    IM_CHECK_EQ_NO_RET(h.app->settings.chartfolders.size(), (size_t)1);
    if (ctx->IsError()) return;
    ctx->SetRef("//Song folders");
    ctx->ItemClick("**/X");
    ctx->SetRef("//Remove folder?");
    ctx->ItemClick("Remove");
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->settings.chartfolders.empty());
    IM_CHECK_NO_RET(hydra::app::Settings::load_file(h.ini_path).chartfolders.empty());
    IM_CHECK_NO_RET(!h.app->settings.is_rescan);
    if (ctx->IsError()) return;
    ctx->SetRef("//Song folders");
    ctx->ItemClick("Close");
    ctx->Yield(2);
    ctx->SetRef("//Hydra");
    IM_CHECK_NO_RET((ctx->ItemInfo("Scan library").ItemFlags & ImGuiItemFlags_Disabled) != 0);
}

ImGuiTable* library_table();  // below, beside the column tests
// Below, beside the click tests.
bool title_is_unique(Harness& h, size_t k);
std::optional<ImRect> drawn_row_rect(ImGuiTestContext* ctx, size_t k);

// The notes paths of the rows on screen, sorted.
std::vector<std::string> shown_paths_sorted(Harness& h) {
    std::vector<std::string> out;
    for (size_t i = 0; i < h.app->library_shown_count(); ++i)
        out.push_back(h.app->library_row_at(i).entry.notespath);
    std::sort(out.begin(), out.end());
    return out;
}

// The notes paths of every library row `keep` holds for, sorted.
std::vector<std::string> library_paths_where(
    Harness& h, const std::function<bool(const hydra::ui::LibraryRow&)>& keep) {
    std::vector<std::string> out;
    for (const hydra::ui::LibraryRow& row : h.app->library.rows())
        if (keep(row)) out.push_back(row.entry.notespath);
    std::sort(out.begin(), out.end());
    return out;
}

// The search box, the chips, the second line and the empty state, on the
// scratch library (every chart in testdata\input). Each expected set of rows
// is read from the scanned rows themselves.
void test_library_search(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    const auto shown = [&] { return h.app->library_shown_count(); };
    const size_t total = h.app->library.rows().size();
    IM_CHECK_RETV(total > 0, );
    const auto chip_ref = [](hydra::ui::StatusChip chip, size_t count) {
        return "**/" + hydra::ui::chip_label(chip, count);
    };

    IM_CHECK_EQ_NO_RET(shown(), total);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists(chip_ref(hydra::ui::StatusChip::All, total).c_str()));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists(chip_ref(hydra::ui::StatusChip::NotAnalyzed, total).c_str()));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET((ctx->ItemInfo(chip_ref(hydra::ui::StatusChip::Stale, 0).c_str()).ItemFlags &
              ImGuiItemFlags_Disabled) != 0);

    // A quoted phrase: the charts in a "Tier 4" folder, and only those.
    const std::vector<std::string> tier4 = library_paths_where(h, [](const hydra::ui::LibraryRow& r) {
        return r.entry.notespath.find("\\Tier 4\\") != std::string::npos ||
               r.entry.notespath.find("/Tier 4/") != std::string::npos;
    });
    IM_CHECK_RETV(!tier4.empty(), );
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "\"tier 4\"");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->search == "\"tier 4\""; }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return shown_paths_sorted(h) == tier4; }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists(chip_ref(hydra::ui::StatusChip::All, tier4.size()).c_str()));
    std::string text = visible_text(h);
    for (size_t i = 0; i < shown(); ++i)
        IM_CHECK_NO_RET(text.find(h.app->library_row_at(i).title) != std::string::npos);

    // Every row shows its folder on the title's second line while a song is
    // open, so the check reads the first row that is wholly on screen and has
    // a row after it, which need not be the open song's row.
    // The frame's text holds every row, on screen or not (FrameText,
    // ui/imgui_setup.h), so the row's title is found by text; a title held
    // inside another row's title could be found there instead, so such a row
    // is passed over.
    // The check needs the row on screen: a folder too wide for the Title cell
    // is drawn cut straight to the screen, leaving no text behind
    // (draw_cut_text, ui/widgets.h), and its full text shows only in the
    // tooltip the cut line carries. So the mouse rests on the row's second
    // line in the Title column while the frame's text is read, and is put
    // back after. Either way the folder lands in the frame's text where the
    // row's Title cell is drawn: after the row's title and before the next
    // row's. The library is drawn before the song panel, so the panel's own
    // title and folder come after every row.
    const auto folder_under_title = [&] {
        ImGuiTable* table = library_table();
        if (table == nullptr) {
            ctx->LogWarning("folder_under_title: no library table");
            return false;
        }
        // Whether row k's title sits inside another shown row's title.
        const auto title_inside_another = [&](size_t k) {
            const std::string title = h.app->library_row_at(k).title;
            for (size_t i = 0; i < shown(); ++i)
                if (i != k && h.app->library_row_at(i).title.find(title) != std::string::npos)
                    return true;
            return false;
        };
        std::optional<size_t> pick;
        std::optional<ImRect> rect;
        for (size_t k = 0; k + 1 < shown() && !pick; ++k) {
            if (h.app->library_row_at(k).title.empty() ||
                hydra::ui::library_cell_text(h.app->library_row_at(k), hydra::ui::kColumnFolder)
                    .empty() ||
                title_inside_another(k))
                continue;
            const std::optional<ImRect> r = drawn_row_rect(ctx, k);
            if (!r) continue;
            pick = k;
            rect = r;
        }
        if (!pick) {
            ctx->LogWarning("folder_under_title: no wholly drawn row with a row after it");
            return false;
        }
        const size_t k = *pick;
        const std::string title = h.app->library_row_at(k).title;
        const std::string next_title = h.app->library_row_at(k + 1).title;
        const std::string folder =
            hydra::ui::library_cell_text(h.app->library_row_at(k), hydra::ui::kColumnFolder);
        ctx->LogInfo("folder_under_title: row %d (%s), folder '%s'", (int)k, title.c_str(),
                     folder.c_str());
        // Three quarters down the row is inside its second line (render_table's
        // row_h, ui/library_table.cpp: two lines and the gap between them).
        const ImGuiTableColumn& title_column = table->Columns[hydra::ui::kColumnTitle];
        // Where the mouse rests now, as ImGui last saw it (the engine's own
        // input record is opaque outside imgui_te_internal.h).
        const ImVec2 back = ImGui::GetIO().MousePos;
        ctx->MouseMoveToPos(ImVec2((title_column.WorkMinX + title_column.WorkMaxX) * 0.5f,
                                   rect->Min.y + rect->GetHeight() * 0.75f));
        const bool drawn = wait_until(ctx, [&] {
            const std::string all = visible_text(h);
            const size_t title_at = all.find(title);
            if (title_at == std::string::npos) return false;
            const size_t folder_at = all.find(folder, title_at + title.size());
            const size_t next_at = all.find(next_title, title_at + title.size());
            return folder_at != std::string::npos && next_at != std::string::npos &&
                   folder_at < next_at;
        }, 5);
        if (ImGui::IsMousePosValid(&back)) ctx->MouseMoveToPos(back);
        if (!drawn)
            ctx->LogWarning("folder_under_title: '%s' not drawn between '%s' and '%s'",
                            folder.c_str(), title.c_str(), next_title.c_str());
        return drawn;
    };

    // With a song open, Folder makes way, so each row shows its folder on
    // the title's second line. No note under the table says where it matched.
    if (ctx->IsError()) return;
    h.app->select(h.app->library_row_at(0).entry, hydra::ui::SelectionSource::Click);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !ctx->ItemExists("**/Folder"); }, 5));
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(folder_under_title());
    IM_CHECK_NO_RET(!on_screen(h, "Matched on"));
    if (ctx->IsError()) return;
    h.app->close_details();
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return ctx->ItemExists("**/Folder"); }, 5));

    // album: limits a word to the album: the rows whose album holds "vector"
    // and no others. The checks below want exactly one such chart.
    const std::vector<std::string> vector_album =
        library_paths_where(h, [](const hydra::ui::LibraryRow& r) {
            return r.searchable.album.find("vector") != std::string::npos;
        });
    IM_CHECK_RETV(vector_album.size() == 1, );
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "album:vector");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->search == "album:vector"; }, 5));
    if (ctx->IsError()) return;
    IM_CHECK(wait_until(ctx, [&] { return shown_paths_sorted(h) == vector_album; }, 5));
    // The album as the table draws it, colour tags removed.
    const std::string album = h.app->library_row_at(0).album;
    const std::string doctor_title = h.app->library_row_at(0).title;
    IM_CHECK_RETV(!album.empty(), );
    IM_CHECK_NO_RET(ctx->ItemExists("**/Album"));
    // With a song open, Album makes way with Charter and Folder, and the
    // album shows on the row's second line instead.
    if (ctx->IsError()) return;
    h.app->select(h.app->library_row_at(0).entry, hydra::ui::SelectionSource::Click);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !ctx->ItemExists("**/Album"); }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, album); }, 5));
    // The user's case: the song stays open and the search box is emptied.
    // Every row still shows its album under the artist, and its folder under
    // the title: the folder line follows the open song, not the search.
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->search.empty() && shown() == total; }, 5));
    if (ctx->IsError()) return;
    ctx->Yield(2);
    // The open song was on screen in the narrow list, so the list moves to
    // keep it there once every row is back (ui/list_scroll.h decides).
    const std::optional<size_t> open_row = [&]() -> std::optional<size_t> {
        for (size_t i = 0; i < shown(); ++i)
            if (h.app->is_selected_row(h.app->library_row_at(i).entry)) return i;
        return std::nullopt;
    }();
    IM_CHECK_RETV(open_row.has_value(), );
    IM_CHECK_RETV(title_is_unique(h, *open_row), );
    const bool open_row_drawn =
        wait_until(ctx, [&] { return drawn_row_rect(ctx, *open_row).has_value(); }, 5);
    if (!open_row_drawn)
        ctx->LogWarning("open song: row %d (%s) is not one wholly drawn row", (int)*open_row,
                        h.app->library_row_at(*open_row).title.c_str());
    IM_CHECK_NO_RET(open_row_drawn);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Album"));
    IM_CHECK_NO_RET(on_screen(h, album));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(folder_under_title());
    if (ctx->IsError()) return;
    const float open_no_search_h =
        ctx->ItemInfo(("**/" + escape_ref(h.app->library_row_at(0).title)).c_str())
            .RectFull.GetHeight();
    h.app->close_details();
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return ctx->ItemExists("**/Album"); }, 5));

    // Only Album hidden, from the header menu: the rows grow a second line
    // that carries the album under Artist. No song is open and Folder is
    // still a column, so the title has no second line and the folder is
    // drawn once.
    ImGuiTable* table = library_table();
    IM_CHECK_RETV(table != nullptr, );
    const std::string doctor_ref = "**/" + escape_ref(doctor_title);
    if (ctx->IsError()) return;
    const float one_line_h = [&] {
        ctx->ItemInputValue("**/##search", "");
        wait_until(ctx, [&] { return h.app->search.empty(); }, 5);
        return ctx->ItemInfo(("**/" + escape_ref(h.app->library_row_at(0).title)).c_str())
            .RectFull.GetHeight();
    }();
    // Album shown, no search: one line. Album hidden by the open song: two,
    // so the row is taller (library_table.cpp, row_h).
    IM_CHECK_GT_NO_RET(open_no_search_h, one_line_h);
    if (ctx->IsError()) return;
    ctx->TableSetColumnEnabled(table->ID, "Album", false);
    ctx->Yield(3);
    IM_CHECK_NO_RET(!table->Columns[hydra::ui::kColumnAlbum].IsEnabled);
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "album:vector");
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return h.app->search == "album:vector" && shown_paths_sorted(h) == vector_album;
    }, 5));
    if (ctx->IsError()) return;
    ctx->Yield(2);
    const float two_line_h = ctx->ItemInfo(doctor_ref.c_str()).RectFull.GetHeight();
    IM_CHECK_GT_NO_RET(two_line_h, one_line_h);
    IM_CHECK_EQ_NO_RET(count_on_screen(h, album), (size_t)1);
    IM_CHECK_EQ_NO_RET(count_on_screen(h, h.app->library_row_at(0).entry.rootfolder), (size_t)1);
    // The album sits in the Artist cell: the frame's text runs title, artist,
    // album line, then the Folder column.
    {
        const std::string all = visible_text(h);
        const hydra::ui::LibraryRow& doctor = h.app->library_row_at(0);
        const size_t title_at = all.find(doctor.title);
        const size_t artist_at = all.find(doctor.artist, title_at);
        const size_t album_at = all.find(album, artist_at);
        const size_t folder_at = all.find(doctor.entry.rootfolder, artist_at);
        IM_CHECK_NO_RET(title_at != std::string::npos && artist_at != std::string::npos);
        IM_CHECK_NO_RET(album_at != std::string::npos && folder_at != std::string::npos);
        IM_CHECK_LT_NO_RET(artist_at, album_at);
        IM_CHECK_LT_NO_RET(album_at, folder_at);
    }
    // No search, Album still hidden: the rows stay two lines tall and the
    // album is still under the artist.
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->search.empty(); }, 5));
    if (ctx->IsError()) return;
    ctx->Yield(2);
    const std::string first_ref = "**/" + escape_ref(h.app->library_row_at(0).title);
    IM_CHECK_EQ_NO_RET(ctx->ItemInfo(first_ref.c_str()).RectFull.GetHeight(), two_line_h);
    IM_CHECK_NO_RET(on_screen(h, album));
    // Album back as a column: one line, and the album is drawn once.
    if (ctx->IsError()) return;
    ctx->TableSetColumnEnabled(table->ID, "Album", true);
    ctx->Yield(3);
    IM_CHECK_EQ_NO_RET(ctx->ItemInfo(first_ref.c_str()).RectFull.GetHeight(), one_line_h);
    IM_CHECK_EQ_NO_RET(count_on_screen(h, album), (size_t)1);

    // Words in any order, across title and artist: every row whose title and
    // artist hold both words, the title's word given second.
    const std::vector<std::string> green_burnout =
        library_paths_where(h, [](const hydra::ui::LibraryRow& r) {
            const std::string both = r.searchable.title + " " + r.searchable.artist;
            return both.find("green") != std::string::npos &&
                   r.searchable.title.find("burnout") != std::string::npos;
        });
    IM_CHECK_RETV(!green_burnout.empty(), );
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "green burnout");
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return h.app->search == "green burnout" && shown_paths_sorted(h) == green_burnout;
    }, 5));

    // A charter stored with colour tags is found and drawn without them:
    // the rows shown are the ones Bloodline charted, and at least one of
    // them is stored with a tag in its charter.
    const std::vector<std::string> bloodline =
        library_paths_where(h, [](const hydra::ui::LibraryRow& r) {
            return r.charter == "Bloodline";
        });
    bool tagged_stored = false;
    for (const hydra::store::ChartLibraryEntry& e :
         h.app->store->list_chart_library(0, static_cast<int>(total)))
        tagged_stored = tagged_stored ||
                        (e.charter.find("<color=") != std::string::npos &&
                         hydra::strip_rich_tags(e.charter) == "Bloodline");
    IM_CHECK_RETV(tagged_stored, );
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "bloodline");
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return h.app->search == "bloodline" && shown_paths_sorted(h) == bloodline;
    }, 5));
    text = visible_text(h);
    IM_CHECK_NO_RET(text.find("Bloodline") != std::string::npos);
    IM_CHECK_NO_RET(text.find("<color=") == std::string::npos);

    // A filter it can't read says so under the box.
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "stars:9");
    IM_CHECK(wait_until(ctx, [&] { return !h.app->library.query().errors.empty(); }, 5));
    IM_CHECK_NO_RET(visible_text(h).find(h.app->library.query().errors[0]) != std::string::npos);

    // Nothing matches: the empty state, with no button of its own. The X by
    // the box is the one way to clear it by mouse, and it brings it all back.
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "zzqx");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return shown() == 0; }, 5));
    IM_CHECK_NO_RET(visible_text(h).find(hydra::app::html::kNothingMatches) != std::string::npos);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Clear search"));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/X##clearsearch");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return shown() == total && h.app->search.empty(); }, 5));

    // Escape in the box clears it; a second Escape leaves the box.
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "chair");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->search == "chair"; }, 5));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##search");
    ctx->KeyPress(ImGuiKey_Escape);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->search.empty(); }, 5));
    if (ctx->IsError()) return;
    ctx->KeyPress(ImGuiKey_Escape);
    ctx->Yield(2);

    // Ctrl+F puts the cursor in the box.
    ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_F);
    ctx->Yield(2);
    IM_CHECK_EQ_NO_RET(ctx->UiContext->ActiveId, ctx->ItemInfo("**/##search").ID);
    if (ctx->IsError()) return;
    ctx->KeyPress(ImGuiKey_Escape);
    ctx->Yield(2);
}

// D115: the Analyze button follows the status chip. With no search, a chip
// alone narrows the table, and the button then reads "Analyze shown (N)..."
// with the heading's N, and the confirm counts those N.
void test_analyze_follows_chip(ImGuiTestContext* ctx) {
    using hydra::ui::StatusChip;
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    IM_CHECK_NO_RET(ctx->ItemExists("Analyze library..."));

    // One chart gets a result, so the Not analyzed chip leaves rows out.
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(batch_search(ctx, "Burnout"));
    if (ctx->IsError()) return;
    dismiss_done(ctx);
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->search.empty(); }, 5));
    const size_t total = h.app->library.rows().size();
    const size_t not_analyzed = h.app->library.counts().not_analyzed;
    IM_CHECK_GT_NO_RET(not_analyzed, size_t{0});
    IM_CHECK_LT_NO_RET(not_analyzed, total);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("Analyze library..."));

    if (ctx->IsError()) return;
    ctx->ItemClick(("**/" + hydra::ui::chip_label(StatusChip::NotAnalyzed, not_analyzed)).c_str());
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->library_shown_count() == not_analyzed; }, 5));
    const std::string heading =
        std::to_string(not_analyzed) + " of " + std::to_string(total) + " charts";
    IM_CHECK_NO_RET(visible_text(h).find(heading) != std::string::npos);
    const std::string label =
        hydra::ui::detail::analyze_shown_label(static_cast<int64_t>(not_analyzed));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return ctx->ItemExists(label.c_str()); }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("Analyze library..."));

    if (ctx->IsError()) return;
    ctx->ItemClick(label.c_str());
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->batch_confirm_pending);
    IM_CHECK_EQ_NO_RET(h.app->batch_scope_charts(), static_cast<int64_t>(not_analyzed));
    if (ctx->IsError()) return;
    ctx->SetRef("//Analyze library");
    ctx->ItemClick("Cancel");
    ctx->Yield(2);

    // Back to All: the whole library, and the button says so.
    ctx->SetRef("//Hydra");
    ctx->ItemClick(("**/" + hydra::ui::chip_label(StatusChip::All, total)).c_str());
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return ctx->ItemExists("Analyze library..."); }, 5));
}

// A chart whose failure a batch kept reads Can't analyze in the Best path
// cell, counts under its own chip, and that chip narrows the table and the
// Analyze button to it (D115). Every corpus chart has Expert drums, but many
// .chart files have no [EasyDrums] section, so the whole corpus is batched at
// Easy and each of those fails for real (NoNotesError, kept by
// app::prepare_failed_chart).
void test_library_cant_analyze(ImGuiTestContext* ctx) {
    using hydra::ui::StatusChip;
    Harness& h = harness(ctx);
    reset_app(h);
    h.app->settings.view_difficulty = "Easy";
    h.app->commit_settings();
    IM_CHECK_NO_RET(h.app->settings.difficulty() == hydra::Difficulty::Easy);
    if (ctx->IsError()) return;
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    const size_t total = h.app->library.rows().size();
    IM_CHECK_NO_RET((ctx->ItemInfo(("**/" + hydra::ui::chip_label(StatusChip::CantAnalyze, 0)).c_str())
                  .ItemFlags &
              ImGuiItemFlags_Disabled) != 0);

    if (ctx->IsError()) return;
    start_library_batch(ctx);
    // A batch that never started can't finish, so the wait ends at once.
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        const hydra::ui::BackgroundJobs& jobs = BackgroundJobsTestDoor::jobs(*h.app);
        return !jobs.held(JobKind::Batch) || jobs.finished(JobKind::Batch);
    }, 300));
    IM_CHECK_NO_RET(BackgroundJobsTestDoor::jobs(*h.app).finished(JobKind::Batch));
    if (ctx->IsError()) return;
    dismiss_done(ctx);
    if (ctx->IsError()) return;
    const size_t failed = h.app->library.counts().cant_analyze;
    IM_CHECK_NO_RET(failed > 0);
    IM_CHECK_NO_RET(failed < total);
    IM_CHECK_EQ_NO_RET(h.app->library.counts().of(StatusChip::All), total);
    if (failed == 0) return;
    const std::string chip = "**/" + hydra::ui::chip_label(StatusChip::CantAnalyze, failed);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return ctx->ItemExists(chip.c_str()); }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET((ctx->ItemInfo(chip.c_str()).ItemFlags & ImGuiItemFlags_Disabled) == 0);

    if (ctx->IsError()) return;
    ctx->ItemClick(chip.c_str());
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->library_shown_count() == failed; }, 5));
    for (size_t i = 0; i < h.app->library_shown_count(); ++i)
        IM_CHECK_NO_RET(h.app->library_row_at(i).status == hydra::store::RecordStatus::CantAnalyze);
    // The cell draws the word: the chip's label and the cell both show it.
    const std::string word = hydra::ui::status_label(hydra::store::RecordStatus::CantAnalyze);
    const std::string text = visible_text(h);
    const size_t first = text.find(word);
    IM_CHECK_NO_RET(first != std::string::npos);
    IM_CHECK_NO_RET(text.find(word, first + word.size()) != std::string::npos);

    // The Analyze button counts the charts on screen.
    const std::string label =
        hydra::ui::detail::analyze_shown_label(static_cast<int64_t>(failed));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return ctx->ItemExists(label.c_str()); }, 5));
    if (ctx->IsError()) return;
    ctx->ItemClick(label.c_str());
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->batch_confirm_pending);
    IM_CHECK_EQ_NO_RET(h.app->batch_scope_charts(), static_cast<int64_t>(failed));
    if (ctx->IsError()) return;
    ctx->SetRef("//Analyze library");
    ctx->ItemClick("Cancel");
    ctx->Yield(2);
}

// Sorting and scrolling: every chart is one scroll away, and only the rows on
// screen are drawn.
void test_library_sort_scroll(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");

    IM_CHECK_NO_RET(h.app->library.sort_column() == hydra::ui::LibrarySort::Title);
    IM_CHECK_NO_RET(h.app->library.ascending());
    const size_t count = h.app->library_shown_count();
    IM_CHECK(count > 0);
    const std::string first = h.app->library_row_at(0).title;
    const std::string last = h.app->library_row_at(count - 1).title;
    IM_CHECK_NO_RET(visible_text(h).find(first) != std::string::npos);
    IM_CHECK_NO_RET(visible_text(h).find("Not analyzed") != std::string::npos);
    IM_CHECK_NO_RET(visible_text(h).find("-----") == std::string::npos);  // no filler rows

    // The table scrolls like any list: its end brings the last title into
    // view. (The harness's text log turns the row clipper off, so every row
    // is submitted while testing; "in view" is judged by the row's place
    // against the table's visible area instead of by what was drawn.)
    ImGuiWindow* table = nullptr;
    for (ImGuiWindow* w : ImGui::GetCurrentContext()->Windows)
        if ((w->Flags & ImGuiWindowFlags_ChildWindow) && std::strstr(w->Name, "##librarytable"))
            table = w;
    IM_CHECK(table != nullptr);
    if (table == nullptr) return;
    const std::string last_ref = "**/" + escape_ref(last);
    const auto last_in_view = [&] {
        ImGuiTestItemInfo info = ctx->ItemInfo(last_ref.c_str(), ImGuiTestOpFlags_NoError);
        return info.ID != 0 && table->InnerRect.Contains(info.RectFull.GetCenter());
    };
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!last_in_view());  // below the fold
    if (ctx->IsError()) return;
    ctx->ScrollToBottom(ImGuiTestRef(table->ID));
    IM_CHECK_NO_RET(wait_until(ctx, last_in_view, 5));

    // The Title header reverses the order; a second click restores it (the
    // ImGui context, and so the table's sort, outlives this test's app).
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Title");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !h.app->library.ascending(); }, 5));
    IM_CHECK_NO_RET(h.app->library_row_at(0).title == last);
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Title");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->library.ascending(); }, 5));
    IM_CHECK_NO_RET(h.app->library_row_at(0).title == first);
}

// The Title column's table, found through its scrolling child window.
ImGuiTable* library_table() {
    ImGuiContext& g = *ImGui::GetCurrentContext();
    for (int i = 0; i < g.Tables.GetMapSize(); ++i)
        if (ImGuiTable* t = g.Tables.TryGetMapData(i))
            if (t->InnerWindow && std::strstr(t->InnerWindow->Name, "##librarytable"))
                return t;
    return nullptr;
}

// The settings panel's Score range box, the chips and the Title column fit
// their room, at the narrowest library and on long data. Geometry, not text:
// the text log records a cut-off string in full.
void test_library_layout(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;

    // A long title opens the song panel, clicked by its title as every test
    // finds a row; then the library goes as narrow as it gets.
    const std::string title = "Tapestry of the Starless Abstract (Shortened)";
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    ctx->ItemClick(("**/" + escape_ref(title)).c_str());
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->open_song_entry() && h.app->open_song_entry()->title == title; },
                        5));
    hydra::ui::remember_library_share(0.01f);
    h.app->library_ui.panel_was_open = false;
    if (ctx->IsError()) return;
    ctx->Yield(3);

    // Score range holds six digits beside its step buttons, in the open
    // settings panel, sized for widest_digits(6).
    h.app->settings.depth_value = 999999;
    ctx->Yield(2);
    // The click analyzed (and saved) this song (D87), and the setting change
    // re-analyzes it (D90): let that settle, so the chip counts below stand still.
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->view_settled(); }, 300));
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    const std::string widest = hydra::ui::widest_digits(6);
    // The sample is six digits.
    IM_CHECK_EQ_NO_RET(widest.size(), size_t{6});
    IM_CHECK_NO_RET(widest.find_first_not_of("0123456789") == std::string::npos);
    if (ctx->IsError()) return;
    IM_CHECK_GE_NO_RET(ctx->ItemInfo("**/##depthvalue").RectFull.GetWidth(),
                hydra::ui::button_slot_width(widest.c_str()));
    if (ctx->IsError()) return;
    IM_CHECK_LE_NO_RET(ctx->ItemInfo("**/##depthvalue/+").RectFull.Max.x,
                ctx->ItemInfo(settings_control(ctx, "##mslimit", "##depthmode")).RectFull.Min.x);
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    if (ctx->IsError()) return;

    // The four chips stay inside the library, wrapping as they must: at
    // 320 px "Analyzed (0)" no longer fits after the other three.
    ImGuiWindow* lib = ctx->WindowInfo("//Hydra/##library").Window;
    IM_CHECK_NO_RET(lib != nullptr);
    if (lib == nullptr) return;
    IM_CHECK_LE_NO_RET(lib->Size.x, hydra::ui::px(hydra::ui::kMinLibraryW) + 1.0f);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    // The labels carry the library's own counts (what the chips draw), which
    // moved when the click analyzed the open song.
    using hydra::ui::StatusChip;
    const StatusChip chip_order[] = {StatusChip::All, StatusChip::NotAnalyzed, StatusChip::Stale,
                                     StatusChip::Analyzed};
    std::string chips[4];
    for (size_t i = 0; i < 4; ++i)
        chips[i] = "**/" + hydra::ui::chip_label(chip_order[i],
                                                  h.app->library.counts().of(chip_order[i]));
    for (const std::string& chip : chips) {
        IM_CHECK_LE_NO_RET(ctx->ItemInfo(chip.c_str()).RectFull.Max.x,
                           lib->ContentRegionRect.Max.x + 0.5f);
        if (ctx->IsError()) return;
    }
    IM_CHECK_GT_NO_RET(ctx->ItemInfo(chips[3].c_str()).RectFull.Min.y,
                ctx->ItemInfo(chips[0].c_str()).RectFull.Min.y);

    // The long title ends inside its cell: nothing in the Title column lays
    // out past the column's edge, while the row stays one click target
    // across every column.
    ImGuiTable* table = library_table();
    IM_CHECK_NO_RET(table != nullptr);
    if (table == nullptr) return;
    const ImGuiTableColumn& title_col = table->Columns[0];
    IM_CHECK_LT_NO_RET(title_col.WorkMaxX - title_col.WorkMinX, ImGui::CalcTextSize(title.c_str()).x);
    IM_CHECK_LE_NO_RET(title_col.ContentMaxXUnfrozen, title_col.WorkMaxX + 0.5f);
    if (ctx->IsError()) return;
    const ImRect row = ctx->ItemInfo(("**/" + escape_ref(title)).c_str()).RectFull;
    IM_CHECK_GE_NO_RET(row.Max.x, table->Columns[table->RightMostEnabledColumn].WorkMaxX);
}

// Every column is as wide as the one width rule (ui/column_widths.h) says for
// the scanned rows. The expected widths come from the production
// place_columns on the table's own measure and room, never worked out here.
// At the narrowest library, with all six columns on, Title stops at its
// header's width and the table scrolls sideways instead.
void test_library_column_widths(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->Yield(3);  // the table settles, then takes the rule's widths
    ImGuiTable* table = library_table();
    IM_CHECK_RETV(table != nullptr && table->InnerWindow != nullptr, );
    const hydra::ui::LibraryViewState::ColumnWidths& cache = h.app->library_ui.column_widths;
    IM_CHECK_EQ(cache.specs.size(), static_cast<size_t>(hydra::ui::kLibraryColumnCount));
    IM_CHECK_NO_RET(hydra::ui::text_shares_sum_to_100(cache.specs));  // the real list
    // The headers left to right are the specs' headers, in the specs' order.
    IM_CHECK_EQ(table->ColumnsCount, static_cast<int>(cache.specs.size()));
    for (int c = 0; c < table->ColumnsCount && c < static_cast<int>(cache.specs.size()); ++c)
        IM_CHECK_STR_EQ_NO_RET(ImGui::TableGetColumnName(table, c),
                        cache.specs[static_cast<size_t>(c)].header.c_str());
    // A header is measured in the font it is drawn in. The Best path cells
    // draw as Notation, but TableHeadersRow draws the header as Label.
    const std::string& best_header =
        cache.specs[static_cast<size_t>(hydra::ui::kColumnBestPath)].header;
    IM_CHECK_EQ_NO_RET(cache.measured.header_widths[hydra::ui::kColumnBestPath],
                hydra::ui::text_size(hydra::ui::TextRole::Label, best_header.c_str()).x);
    hydra::ui::ColumnLayout layout;
    auto check_rule_widths = [&] {
        layout = hydra::ui::place_columns(cache.measured, cache.specs, cache.room);
        for (int c = 0; c < table->ColumnsCount; ++c) {
            if (!table->Columns[c].IsEnabled) continue;
            ctx->LogInfo("column %d: %.1f, rule %.1f", c, table->Columns[c].WidthGiven,
                         layout.widths[static_cast<size_t>(c)]);
            IM_CHECK_EQ_NO_RET(table->Columns[c].WidthGiven, layout.widths[static_cast<size_t>(c)]);
        }
    };
    for (int c = 0; c < table->ColumnsCount; ++c) IM_CHECK_NO_RET(table->Columns[c].IsEnabled);
    check_rule_widths();
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!table->InnerWindow->ScrollbarX);  // the wide library fits every column

    // The song panel opens and the library goes as narrow as it gets. The
    // panel hides Album, Charter and Folder; they come back from the header
    // menu, so the six headers alone are wider than the library.
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    const std::string title = h.app->library_row_at(0).title;
    ctx->ItemClick(("**/" + escape_ref(title)).c_str());
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->open_song_entry() && h.app->open_song_entry()->title == title; },
                        5));
    hydra::ui::remember_library_share(0.01f);
    h.app->library_ui.panel_was_open = false;  // the split sets its width next frame
    if (ctx->IsError()) return;
    ctx->Yield(3);
    // Each enable opens the header menu on the rightmost header. The columns
    // take their new widths over a few frames, so the table settles before
    // the next click looks for that header.
    ctx->TableSetColumnEnabled(table->ID, "Album", true);
    ctx->Yield(3);
    ctx->TableSetColumnEnabled(table->ID, "Charter", true);
    ctx->Yield(3);
    ctx->TableSetColumnEnabled(table->ID, "Folder", true);
    ctx->Yield(3);
    for (int c = 0; c < table->ColumnsCount; ++c) IM_CHECK_NO_RET(table->Columns[c].IsEnabled);
    check_rule_widths();
    if (ctx->IsError()) return;
    const float title_w = table->Columns[hydra::ui::kColumnTitle].WidthGiven;
    IM_CHECK_GE_NO_RET(title_w, cache.measured.header_widths[hydra::ui::kColumnTitle]);
    IM_CHECK_EQ_NO_RET(layout.inner_width, layout.min_inner_width);  // every text column at its floor
    IM_CHECK_GT_NO_RET(layout.inner_width, cache.room.available);
    IM_CHECK_NO_RET(table->InnerWindow->ScrollbarX);
}

// Every shown column's width as ImGui gave it this frame.
std::vector<float> given_widths(const ImGuiTable* table) {
    std::vector<float> out;
    for (int c = 0; c < table->ColumnsCount; ++c)
        out.push_back(table->Columns[c].IsEnabled ? table->Columns[c].WidthGiven : -1.0f);
    return out;
}

// What the cells say never moves a column (the user's decision 1, 2026-10-14).
// A batch turns every Best path cell from "Not analyzed" into "<score>  <path>",
// and turning 2x Bass off turns them back; the widths stay put both times.
void test_library_widths_hold(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->Yield(3);  // the table settles, then takes the rule's widths
    ImGuiTable* table = library_table();
    IM_CHECK_RETV(table != nullptr, );
    const std::vector<float> before = given_widths(table);
    const auto check_held = [&](const char* when) {
        const std::vector<float> now = given_widths(table);
        for (size_t c = 0; c < before.size(); ++c) {
            ctx->LogInfo("%s, column %zu: %.1f, before %.1f", when, c, now[c], before[c]);
            IM_CHECK_EQ_NO_RET(now[c], before[c]);
        }
    };

    // A batch over the corpus fills the Best path cells.
    start_library_batch(ctx);
    IM_CHECK_RETV(wait_until(ctx, [&] {
        return BackgroundJobsTestDoor::jobs(*h.app).finished(JobKind::Batch);
    }, 300), );
    dismiss_done(ctx);
    const size_t analyzed = h.app->library.counts().analyzed;
    IM_CHECK_GT_NO_RET(analyzed, size_t{0});
    if (ctx->IsError()) return;
    ctx->Yield(3);
    check_held("after the batch");

    // 2x Bass off: no record matches the new settings, so the cells change back.
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(h.app->settings.view_bass2x);  // the default the test relies on
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##bass2x");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !h.app->settings.view_bass2x; }, 5));
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return h.app->view_settled() && h.app->library.counts().analyzed != analyzed;
    }, 30));
    if (ctx->IsError()) return;
    ctx->Yield(3);
    check_held("after 2x Bass off");

    // And back on, which brings the batch's results back.
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->ItemClick("**/##bass2x");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->settings.view_bass2x; }, 5));
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return h.app->view_settled() && h.app->library.counts().analyzed == analyzed;
    }, 30));
    if (ctx->IsError()) return;
    ctx->Yield(3);
    check_held("after 2x Bass on");
}

// The Library's scrolling child window.
ImGuiWindow* library_table_window() {
    ImGuiTable* table = library_table();
    return table ? table->InnerWindow : nullptr;
}

// Whether no other shown row has row k's title (rows are found by title).
bool title_is_unique(Harness& h, size_t k) {
    const std::string& title = h.app->library_row_at(k).title;
    size_t same = 0;
    for (size_t i = 0; i < h.app->view_row_count(); ++i)
        if (h.app->library_row_at(i).title == title) ++same;
    return same == 1;
}

// Row k of the table (in view order), found by its title as every test finds
// a row. A title two shown rows share would find the wrong one, so that fails.
ImRect row_rect(ImGuiTestContext* ctx, size_t k) {
    Harness& h = harness(ctx);
    IM_CHECK_RETV(title_is_unique(h, k), ImRect());
    const std::string& title = h.app->library_row_at(k).title;
    return ctx->ItemInfo(("//Hydra/**/" + escape_ref(title)).c_str()).RectFull;
}

// The first shown row, from row `from` on, that sits wholly in the lower half
// of the list's visible area; none when there is none.
std::optional<size_t> row_in_lower_half(ImGuiTestContext* ctx, const ImGuiWindow* list,
                                        size_t from) {
    Harness& h = harness(ctx);
    const float middle = list->InnerRect.GetCenter().y;
    for (size_t k = from; k < h.app->view_row_count(); ++k) {
        if (!title_is_unique(h, k)) continue;
        const ImRect r = row_rect(ctx, k);
        if (r.Min.y > middle && fully_shown(list, r)) return k;
    }
    return std::nullopt;
}

// Row k's rect when it is wholly on screen; none otherwise, including when
// the clipper skipped it. row_rect is the same lookup for a row that must be
// there.
std::optional<ImRect> drawn_row_rect(ImGuiTestContext* ctx, size_t k) {
    Harness& h = harness(ctx);
    const std::string& title = h.app->library_row_at(k).title;
    const ImGuiTestItemInfo info =
        ctx->ItemInfo(("//Hydra/**/" + escape_ref(title)).c_str(), ImGuiTestOpFlags_NoError);
    if (info.ID == 0 || !fully_shown(library_table_window(), info.RectFull)) return std::nullopt;
    return info.RectFull;
}

// A click on a row selects it and opens the song panel. The panel makes the
// rows two lines tall, and the clicked song stays at the same height on
// screen; closing the panel makes them one line again, and the song still
// stays put (the user's rule: a click never moves the song under the
// pointer). The clicked row sits in the lower half of a list scrolled to its
// middle, where a list that kept its pixel offset would lose it.
void test_library_click_keeps_row_in_place(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->Yield(3);
    ImGuiTable* table = library_table();
    ImGuiWindow* list = library_table_window();
    IM_CHECK_RETV(table != nullptr && list != nullptr, );
    IM_CHECK_GT_NO_RET(list->ScrollMax.y, 0.0f);  // the corpus is taller than the list
    ImGui::SetScrollY(list, IM_TRUNC(list->ScrollMax.y * 0.5f));
    if (ctx->IsError()) return;
    ctx->Yield(3);
    IM_CHECK_GT_NO_RET(list->Scroll.y, 0.0f);

    if (ctx->IsError()) return;
    const std::optional<size_t> k = row_in_lower_half(ctx, list, 0);
    IM_CHECK_RETV(k.has_value(), );
    const std::string title = h.app->library_row_at(*k).title;
    const ImRect before = row_rect(ctx, *k);
    if (ctx->IsError()) return;
    const float y_before = before.Min.y - list->InnerRect.Min.y;
    const float row_h_before = table->RowMinHeight;
    // ImGui keeps a scroll offset in whole pixels (it rounds the target), so
    // the row may land up to one pixel from where it was.
    const float tolerance = 1.0f;

    // The row is found where it sits now, and is the same height on screen.
    const auto check_in_place = [&](const char* when, bool taller) {
        const std::optional<ImRect> now = drawn_row_rect(ctx, *k);
        if (!now) {
            ctx->LogInfo("%s: the clicked row is not wholly on screen (scroll %.1f)", when,
                         list->Scroll.y);
            IM_CHECK_RETV(now.has_value(), );
        }
        const float y_now = now->Min.y - list->InnerRect.Min.y;
        ctx->LogInfo("%s: row top %.1f below the list's top, before the click %.1f; "
                     "row height %.1f, before %.1f",
                     when, y_now, y_before, now->GetHeight(), before.GetHeight());
        if (taller) {
            IM_CHECK_GT_NO_RET(now->GetHeight(), before.GetHeight());
        } else {
            IM_CHECK_EQ_NO_RET(now->GetHeight(), before.GetHeight());
        }
        IM_CHECK_LE_NO_RET(ImAbs(y_now - y_before), tolerance);
    };

    ctx->SetRef("//Hydra");
    ctx->ItemClick(("**/" + escape_ref(title)).c_str());
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->open_song_entry() && h.app->open_song_entry()->title == title; },
                        5));
    // The panel hides Album, which puts it under the artist: two-line rows.
    if (ctx->IsError()) return;
    IM_CHECK_RETV(wait_until(ctx, [&] { return table->RowMinHeight > row_h_before; }, 5), );
    ctx->Yield(3);  // the list's new scroll lands a frame after the rows change
    check_in_place("panel open", true);
    if (ctx->IsError()) return;

    ctx->ItemClick("**/X##closepanel");
    IM_CHECK_RETV(wait_until(ctx, [&] { return table->RowMinHeight == row_h_before; }, 5), );
    ctx->Yield(3);
    IM_CHECK_NO_RET(h.app->open_song_entry() && h.app->open_song_entry()->title == title);  // still selected
    if (ctx->IsError()) return;
    check_in_place("panel closed", false);
}

// Next in the song panel moves the list only for a row that is not wholly on
// screen, and only until that row's bottom meets the list's bottom edge (the
// user's answer 4). Previous to a row already on screen moves nothing.
void test_library_next_scrolls_just_enough(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->Yield(3);
    ImGuiWindow* list = library_table_window();
    IM_CHECK_RETV(list != nullptr, );

    // The panel opens on a row in the lower half of the view.
    const std::optional<size_t> start = row_in_lower_half(ctx, list, 0);
    IM_CHECK_RETV(start.has_value(), );
    const std::string title = h.app->library_row_at(*start).title;
    ctx->SetRef("//Hydra");
    ctx->ItemClick(("**/" + escape_ref(title)).c_str());
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->open_song_entry() && h.app->open_song_entry()->title == title; },
                        5));
    if (ctx->IsError()) return;
    ctx->Yield(3);

    // Next, one row at a time, until the list moves. Every row it passes on
    // the way was on screen, so the list holds still for those. The cap is
    // the corpus's row count: the list must move before Next runs out.
    const size_t rows = h.app->view_row_count();
    std::optional<size_t> moved_at;
    for (size_t k = *start + 1; k < rows && !ctx->IsError(); ++k) {
        const float scroll = list->Scroll.y;
        const bool was_shown = fully_shown(list, row_rect(ctx, k));
        ctx->ItemClick("**/>##nextsong");
        IM_CHECK_RETV(wait_until(ctx, [&] {
            return h.app->open_song_entry() && h.app->open_song_entry()->notespath == h.app->view_row(k).notespath;
        }, 5), );
        ctx->Yield(3);
        if (list->Scroll.y != scroll) {
            ctx->LogInfo("row %zu moved the list from %.1f to %.1f (it was %s)", k, scroll,
                         list->Scroll.y, was_shown ? "on screen" : "off screen");
            IM_CHECK_NO_RET(!was_shown);
            moved_at = k;
            break;
        }
    }
    IM_CHECK_RETV(moved_at.has_value(), );

    // The row came in at the bottom edge, not the middle.
    if (ctx->IsError()) return;
    const ImRect row = row_rect(ctx, *moved_at);
    if (ctx->IsError()) return;
    const float spacing = ImGui::GetStyle().ItemSpacing.y;
    ctx->LogInfo("row bottom %.1f, list bottom %.1f, spacing %.1f", row.Max.y,
                 list->InnerRect.Max.y, spacing);
    IM_CHECK_NO_RET(fully_shown(list, row));
    IM_CHECK_GE_NO_RET(row.Max.y, list->InnerRect.Max.y - spacing);

    // Previous goes to the row above, which is on screen: nothing moves.
    const float scroll = list->Scroll.y;
    if (ctx->IsError()) return;
    ctx->ItemClick("**/<##prevsong");
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return h.app->open_song_entry() && h.app->open_song_entry()->notespath == h.app->view_row(*moved_at - 1).notespath;
    }, 5));
    if (ctx->IsError()) return;
    ctx->Yield(3);
    IM_CHECK_EQ_NO_RET(list->Scroll.y, scroll);
}

// A hydra_ui.ini that only records a sort on Best path (what sorting by it,
// quitting and restarting leaves) keeps the columns in their order. Dear
// ImGui (ocornut/imgui#9519) moves the sorted column to the front on such a
// load; keep_table_column_order() is why the columns stay.
void test_library_column_order(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    ImGuiTable* table = library_table();
    IM_CHECK_NO_RET(table != nullptr);
    if (table == nullptr) return;
    const int best = hydra::ui::kColumnBestPath;
    auto load_sort = [&](int column, char dir) {
        char ini[128];
        std::snprintf(ini, sizeof(ini), "[Table][0x%08X,%d]\nColumn %d  Sort=0%c ID=0x%08X\n",
                      table->ID, hydra::ui::kLibraryColumnCount, column, dir,
                      table->Columns[column].ID);
        // As at startup: this line is the table's only saved entry (a load on
        // top of an existing entry would add a second one ImGui never reads).
        ImGui::ClearIniSettings();
        ImGui::LoadIniSettingsFromMemory(ini);
        ctx->Yield(3);
    };

    if (ctx->IsError()) return;
    load_sort(best, '^');
    IM_CHECK_EQ_NO_RET(table->Columns[best].SortOrder, 0);  // the line loaded
    for (int n = 0; n < table->ColumnsCount; ++n)
        IM_CHECK_EQ_NO_RET(table->Columns[n].DisplayOrder, n);

    // Back to Title ascending: the table (and so its sort) outlives this test.
    if (ctx->IsError()) return;
    load_sort(0, 'v');
    IM_CHECK_EQ_NO_RET(table->Columns[0].SortOrder, 0);
    IM_CHECK_EQ_NO_RET(table->Columns[best].SortOrder, -1);
}

// Charter and Folder show with the song panel closed, even when hydra_ui.ini
// saved them hidden (the column-widths handoff, Finding 1). ImGui reads a
// table's saved state during its first frame, so the library table says which
// columns the panel wants only once that frame is over. Said any sooner, the
// saved "hidden" would win at every start.
// This rebuilds that start: the table is dropped so its next frame is a first
// one, and the only saved entry hides both columns. Then a saved entry with no
// Album column still lands on the columns it named.
void test_library_columns_at_start(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    // A first scan draws the table once, for its ID and its columns' IDs.
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    ImGuiTable* table = library_table();
    IM_CHECK_RETV(table != nullptr, );
    std::string ini;
    char line[96];
    std::snprintf(line, sizeof(line), "[Table][0x%08X,%d]\n", table->ID,
                  hydra::ui::kLibraryColumnCount);
    ini += line;
    for (int c = 0; c < table->ColumnsCount; ++c) {
        const bool hidden = c == hydra::ui::kColumnCharter || c == hydra::ui::kColumnFolder;
        std::snprintf(line, sizeof(line), "Column %d  Visible=%d ID=0x%08X\n", c, hidden ? 0 : 1,
                      table->Columns[c].ID);
        ini += line;
    }

    // A fresh app with no rows draws no table. The table goes, and the saved
    // entry is the only one, as at startup; the scan then brings the table
    // back for its first frame.
    const auto start_with = [&](const std::string& saved) {
        reset_app(h);
        if (h.app->details_open()) return false;
        ImGui::TableRemove(table);
        ImGui::ClearIniSettings();
        ImGui::LoadIniSettingsFromMemory(saved.c_str());
        scan_library(ctx);
        if (ctx->IsError()) return false;
        ctx->Yield(3);
        table = library_table();
        return table != nullptr;
    };
    IM_CHECK_RETV(start_with(ini), );
    IM_CHECK_NO_RET(!h.app->details_open());
    IM_CHECK_NO_RET(table->Columns[hydra::ui::kColumnCharter].IsEnabled);
    IM_CHECK_NO_RET(table->Columns[hydra::ui::kColumnFolder].IsEnabled);

    // A hydra_ui.ini with no Album column: five columns, Artist hidden
    // and the sort on Best path, highest first. ImGui keys each saved column
    // by its header label's hash, so the inserted Album takes no saved line:
    // it starts shown, and the old lines land on the columns they named.
    const char* const old_headers[] = {"Title", "Artist", "Charter", "Folder", "Best path"};
    ini.clear();
    std::snprintf(line, sizeof(line), "[Table][0x%08X,%d]\n", table->ID,
                  static_cast<int>(std::size(old_headers)));
    ini += line;
    for (int c = 0; c < static_cast<int>(std::size(old_headers)); ++c) {
        const std::string_view header = old_headers[c];
        std::snprintf(line, sizeof(line), "Column %d  Visible=%d%s ID=0x%08X\n", c,
                      header == "Artist" ? 0 : 1, header == "Best path" ? " Sort=0^" : "",
                      ImHashStr(old_headers[c]));
        ini += line;
    }
    if (ctx->IsError()) return;
    IM_CHECK_RETV(start_with(ini), );
    IM_CHECK_NO_RET(!table->Columns[hydra::ui::kColumnArtist].IsEnabled);
    IM_CHECK_NO_RET(table->Columns[hydra::ui::kColumnAlbum].IsEnabled);
    IM_CHECK_NO_RET(table->Columns[hydra::ui::kColumnCharter].IsEnabled);
    IM_CHECK_NO_RET(table->Columns[hydra::ui::kColumnFolder].IsEnabled);
    IM_CHECK_NO_RET(table->Columns[hydra::ui::kColumnBestPath].IsEnabled);
    IM_CHECK_NO_RET(h.app->library.sort_column() == hydra::ui::LibrarySort::BestPath);
    IM_CHECK_NO_RET(!h.app->library.ascending());
    // The next test starts from the table's own defaults.
    ImGui::TableRemove(table);
    ImGui::ClearIniSettings();
}

// The first column of the first row `sql` returns, or -1 when it fails.
int64_t number_in_file(const std::string& path, const std::string& sql) {
    return hydra::test::first_int_on_file(path, sql).value_or(-1);
}

// Waits until a scan is held by `hold` and the strip has drawn it, then sets
// the ref on the main window. False, with the test failed, when none is.
bool wait_scan_held(ImGuiTestContext* ctx, Harness& h, const ScanHold& hold) {
    IM_CHECK_RETV(wait_until(ctx, [&] { return hold.held() > 0; }, 10), false);
    IM_CHECK_RETV(hold.held() == 1 && h.app->scan_running(), false);
    ctx->Yield(3);
    ctx->SetRef("//Hydra");
    return true;
}

}  // namespace

// Waits until the scan is collected (AppState::last_scan), then a few frames
// for what it leaves on screen, and sets the ref on the main window. False,
// with the test failed, when no scan is. Shared with uitest_pacing.cpp, which
// declares it.
bool wait_scan_collected(ImGuiTestContext* ctx, Harness& h) {
    IM_CHECK_RETV(wait_until(ctx, [&] {
        return !h.app->request_scan && !BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Scan) &&
               h.app->last_scan.has_value();
    }, 60), false);
    ctx->Yield(2);
    ctx->SetRef("//Hydra");
    return true;
}

namespace {

// The titles of the startup test's songs.
constexpr const char* kStartupTitles[] = {"Startup Song One", "Startup Song Two"};

// Writes the startup test's two songs into a fresh scratch folder: the notes
// of two corpus charts, each beside a song.ini that gives it one of
// kStartupTitles. Returns the folder, or "" if a step failed.
std::string write_startup_songs(Harness& h) {
    const fs::path tier = fs::u8path(corpus::root()) / "common" / "IB24" / "T1";
    const fs::path songs = fs::u8path(h.temp_dir) / "startup_songs";
    constexpr const char* kCharts[] = {"Allister - Overrated", "Hawthorne Heights - Saying Sorry"};
    static_assert(std::size(kCharts) == std::size(kStartupTitles));
    std::error_code ec;
    fs::remove_all(songs, ec);
    for (size_t i = 0; i < std::size(kCharts); ++i) {
        const fs::path folder = songs / kStartupTitles[i];
        if (!fs::create_directories(folder, ec)) return "";
        if (!fs::copy_file(tier / kCharts[i] / "notes.mid", folder / "notes.mid", ec)) return "";
        std::ofstream ini(folder / "song.ini");
        ini << "[song]\nname = " << kStartupTitles[i]
            << "\nartist = Startup Artist\ncharter = Startup Charter\n";
        ini.close();
        if (!ini) return "";
    }
    return songs.u8string();
}

// Writes a library file in the layout Hydra 2.2.0 to 2.7.0 wrote: the two
// charts in `songs` (write_startup_songs) and three results. One result is
// from before the stars column (a score and no stars), which the conversion
// leaves behind. Returns the file's path, or "" if a step failed.
std::string write_v220_library(Harness& h, const std::string& songs) {
    const std::string path = h.temp_dir + "\\v220_seed.db";
    if (!hydra::store::remove_with_side_files(path)) return "";
    // The ids are the scan's own, so the open's scan knows both charts again.
    std::vector<hydra::store::ChartLibraryEntry> charts =
        hydra::app::discover_charts(std::vector<std::string>{songs}).first;
    if (charts.size() != std::size(kStartupTitles) || charts[0].md5 == charts[1].md5) return "";
    // No fingerprint: the open's scan reads both files instead of taking
    // these rows' word for them.
    for (hydra::store::ChartLibraryEntry& chart : charts) chart.sig = hydra::store::ChartFingerprint{};
    {
        hydra::store::RecordStore seed = hydra::store::RecordStoreTestDoor::open(path);
        hydra::store::RecordStoreTestDoor::rebuild_chart_library(seed, charts);
    }
    const std::string first = "'" + charts[0].md5.text() + "'";
    const std::string second = "'" + charts[1].md5.text() + "'";
    // The record tables go and the results table comes in as 2.2.0 made it,
    // with literal rows.
    const std::string sql =
        std::string("DROP TABLE record_paths; DROP TABLE records; DROP TABLE profiles;") +
        hydra::test::kV220ResultsTableSql +
        ";INSERT INTO results (result_id, hyhash, chartmode, hyversion, sp_cap, ms_enabled,"
        " ms_value, depth_mode, depth_value, legacy_fills, bestpath, score, stars, rules_fp)"
        " VALUES"
        " (1, " + first + ", 'mode', 'v', 8, 0, 0, 0, 2, 0, '1', 1000, 5, x''),"
        " (2, " + second + ", 'mode', 'v', 8, 0, 0, 0, 2, 0, '1', 2000, 6, x''),"
        " (3, " + second + ", 'other', 'v', 8, 0, 0, 0, 2, 0, '1', 3000, NULL, x'');";
    if (!hydra::test::run_sql_on_file(path, sql)) return "";
    return path;
}

// The window keeps drawing while the store opens (ADR 0026). A
// 2.2.0 library file makes the open convert its results to records; an
// OpenGate holds that open on its worker thread, and the frames still come
// with the upgrade's screen on them, in the words the user chose for it. Once
// the gate opens, the library lists the file's charts with their results and
// nothing was set aside. The scan that open asks for is held until those are
// checked, and they are checked again once it has ended.
void test_startup_screen(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    const std::string songs = write_startup_songs(h);
    IM_CHECK(!songs.empty());
    const std::string seed = write_v220_library(h, songs);
    IM_CHECK(!seed.empty());
    // The app's one song folder is the one that holds the library's charts.
    hydra::app::Settings settings = scratch_settings();
    settings.chartfolders = {songs};
    const std::string ini = h.temp_dir + "\\v220_settings.ini";
    IM_CHECK(settings.save_file(ini));
    const std::string seed_before = h.seed_db;
    const std::string ini_before = h.seed_ini;
    h.seed_db = seed;
    h.seed_ini = ini;
    OpenGate gate;  // before reset_app: the open starts in AppState's constructor
    ScanHold scan;
    reset_app(h, "", /*wait_store=*/false);
    h.seed_db = seed_before;
    h.seed_ini = ini_before;

    const int frame_before = ImGui::GetFrameCount();
    const bool upgrade_screen_drawn = wait_until(ctx, [&] {
        const std::string text = visible_text(h);
        return text.find("Updating your library file for this version of Hydra") !=
                   std::string::npos &&
               text.find("This happens once. Your charts and results are kept.") !=
                   std::string::npos &&
               text.find("Updating the results table...") != std::string::npos;
    }, 10);
    IM_CHECK_NO_RET(upgrade_screen_drawn);
    // Frames kept coming while the open was held, and it is still held.
    IM_CHECK_NO_RET(ImGui::GetFrameCount() > frame_before);
    IM_CHECK_NO_RET(!h.app->store_ready());
    IM_CHECK_NO_RET(gate.started() > 0);
    // The bar under the words is fed by the store's own count of rows to
    // convert.
    const hydra::ui::StoreOpenProgress held = h.app->store_open_progress();
    IM_CHECK_NO_RET(held.step == hydra::ui::StoreOpenProgress::Step::ConvertingRecords);
    IM_CHECK_NO_RET(held.upgrading);
    IM_CHECK_NO_RET(held.rows_total > 0);

    gate.open();
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->store_ready(); }, 30));
    IM_CHECK_NO_RET(!h.app->store_open_failed());
    // Both songs are listed and drawn. The two results with stars became
    // records; the one without did not.
    const auto check_songs_and_records = [&] {
        IM_CHECK_EQ_NO_RET(h.app->library.rows().size(), size_t{2});
        for (const char* title : kStartupTitles) {
            if (ctx->IsError()) return;
            IM_CHECK_NO_RET(wait_until(ctx, [&] { return text_drawn(h, title); }, 5));
        }
        IM_CHECK_EQ_NO_RET(number_in_file(h.db_path, hydra::test::kResultsRowCountSql), int64_t{2});
    };
    check_songs_and_records();
    if (ctx->IsError() || !wait_scan_held(ctx, h, scan)) return;
    scan.release();
    if (!wait_scan_collected(ctx, h)) return;
    IM_CHECK_NO_RET(!h.app->last_scan->cancelled && h.app->last_scan->errors.empty());
    IM_CHECK_EQ_NO_RET(h.app->last_scan->charts_found, 2);
    check_songs_and_records();
    // A file that converts is never set aside.
    for (const std::string& file :
         hydra::store::with_side_files(hydra::store::set_aside_path(h.db_path)))
        IM_CHECK_NO_RET(!fs::exists(fs::u8path(file)));
    // The results table is gone.
    IM_CHECK_EQ_NO_RET(number_in_file(h.db_path,
                               "SELECT COUNT(*) FROM sqlite_master WHERE name = 'results'"),
                int64_t{0});
}

// The startup library read shows a counted bar (ADR 0026). On a file that
// needs no upgrade, the startup box shows the chart-list step's line over a
// counted bar. A StartupDrawn OpenGate holds the open at that step's first
// report, 0 of N, N being the scanned corpus's chart count. The box is read
// and saved as a picture there. The gate holds once: the open then finishes
// inside one wait cap, where a gate that held again at every row's report
// would take the hold once per chart.
void test_startup_library_read_bar(ImGuiTestContext* ctx) {
    using Step = hydra::ui::StoreOpenProgress::Step;
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    const int64_t charts = h.app->store->chart_library_count();
    IM_CHECK_RETV(charts > 1, );
    // VACUUM INTO copies what the open store holds, its write-ahead log included.
    const std::string seed = h.temp_dir + "\\startup_read_seed.db";
    std::error_code ec;
    fs::remove(fs::u8path(seed), ec);
    IM_CHECK_RETV(hydra::test::run_sql_on_file(h.db_path, "VACUUM INTO '" + seed + "'"), );

    // Seconds the gate holds once the box is drawn. Over a second per chart
    // the corpus's charts would far outlast the wait cap below.
    constexpr double kHoldS = 1.0;
    const std::string seed_before = h.seed_db;
    h.seed_db = seed;
    OpenGate gate(OpenHold::StartupDrawn, kHoldS);  // before reset_app: the open starts there
    reset_app(h, "", /*wait_store=*/false);
    h.seed_db = seed_before;

    // The words come from the open's own label and the bar's own format.
    hydra::ui::StoreOpenProgress reading_charts;
    reading_charts.step = Step::ReadingCharts;
    const std::string first_line = reading_charts.label();
    const std::string count = "0 / " + hydra::group_thousands(charts);
    // This wait draws frames but never tells the gate a startup frame was
    // drawn (wait_store_drawing does that), so the open stays held meanwhile.
    IM_CHECK_RETV(wait_until(ctx, [&] { return on_screen(h, first_line) && on_screen(h, count); },
                             10), );
    const hydra::ui::StoreOpenProgress held = h.app->store_open_progress();
    IM_CHECK_NO_RET(held.step == Step::ReadingCharts);
    IM_CHECK_NO_RET(!held.upgrading);
    IM_CHECK_EQ_NO_RET(held.rows_done, uint64_t{0});
    IM_CHECK_EQ_NO_RET(held.rows_total, static_cast<uint64_t>(charts));
    IM_CHECK_NO_RET(!on_screen(h, "Updating your library file for this version of Hydra"));
    IM_CHECK_NO_RET(!h.app->store_ready());
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(screenshot(ctx, "startup-library-read.png"));

    // Now the gate learns the box was drawn, and lets go after its hold.
    if (ctx->IsError()) return;
    const DrawnStart opened = wait_store_drawing(
        ctx, h, kHoldS + std::chrono::duration<double>(testwait::kWaitCap).count());
    IM_CHECK_STR_EQ_NO_RET(opened.failure.c_str(), "");
    IM_CHECK_NO_RET(!opened.still_starting);
    IM_CHECK_EQ_NO_RET(gate.started(), 1);
    IM_CHECK_EQ_NO_RET(h.app->library.rows().size(), static_cast<size_t>(charts));
}

// Removes the set-aside copy of the harness's library file when it goes, so
// a failed check cannot leave one for startup-screen to find.
struct SetAsideCleanup {
    std::string db;
    void remove() const {
        for (const std::string& file :
             hydra::store::with_side_files(hydra::store::set_aside_path(db))) {
            std::error_code ec;
            fs::remove(fs::u8path(file), ec);
        }
    }
    ~SetAsideCleanup() { remove(); }
};

// D115 A1-6b (user decision 2026-10-14): a library file older than 2.2.0 is
// set aside and Hydra starts a fresh library. The sentence for main.cpp's
// information box waits until the box closes, frames go on drawing without a
// scan meanwhile, and closing it starts the scan of the ini's chart folders.
// The box itself is Windows'; this test plays its part with
// startup_notice_closed, as main.cpp does.
void test_old_library_set_aside(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    // A real 2.1.0 file, copied: the checked-in one is never opened.
    const std::string fixture = corpus::testdata_root() + "/store/v2.1.0-schema4.db";
    const std::string seed = h.temp_dir + "\\v210_seed.db";
    std::error_code ec;
    IM_CHECK(fs::copy_file(fs::u8path(fixture), fs::u8path(seed),
                           fs::copy_options::overwrite_existing, ec));
    const SetAsideCleanup cleanup{h.db_path};
    cleanup.remove();
    const std::string seed_before = h.seed_db;
    h.seed_db = seed;
    reset_app(h);
    h.seed_db = seed_before;

    IM_CHECK_NO_RET(h.app->store_ready());
    IM_CHECK_NO_RET(fs::exists(fs::u8path(hydra::store::set_aside_path(h.db_path))));
    IM_CHECK_NO_RET(h.app->library.rows().empty());
    IM_CHECK_STR_EQ_NO_RET(h.app->startup_notice().c_str(),
                    hydra::app::old_library_set_aside_notice(h.db_path).c_str());
    // Frames draw while the box is up, and no scan starts behind it.
    if (ctx->IsError()) return;
    ctx->Yield(3);
    IM_CHECK_NO_RET(!BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Scan));
    IM_CHECK_NO_RET(!h.app->startup_notice().empty());

    h.app->startup_notice_closed();
    IM_CHECK_NO_RET(h.app->startup_notice().empty());
    if (ctx->IsError()) return;
    IM_CHECK_RETV(wait_until(ctx, [&] { return !jobs_busy(h) && h.app->last_scan.has_value(); }, 60), );
    // The scan found every chart the ini's folders hold, as the scan's own
    // discovery reads them, and the fresh library shows each of them.
    const size_t in_folders =
        hydra::app::discover_charts(h.app->settings.chartfolders).first.size();
    IM_CHECK_RETV(in_folders > 0, );  // the harness's ini names the corpus
    IM_CHECK_EQ_NO_RET(static_cast<size_t>(h.app->last_scan->charts_found), in_folders);
    IM_CHECK_EQ_NO_RET(h.app->library.rows().size(), in_folders);
    IM_CHECK_EQ_NO_RET(h.app->library_shown_count(), in_folders);
}

// Scans the corpus, then restarts the app on a copy of that library, changed
// by `sql` when it is given. Returns how many rows the library showed, or 0
// when a step failed. The open has finished when it returns, and no frame has
// started its scan yet. `before_restart` runs after the first scan and before
// the restart, so a test can set a seam that only the open's scan meets.
size_t restart_on_scanned_library(ImGuiTestContext* ctx, Harness& h, const std::string& sql,
                                  const std::function<void()>& before_restart = {}) {
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return 0;
    const size_t rows = h.app->library_shown_count();
    // VACUUM INTO copies what the open store holds, its write-ahead log included.
    const std::string seed = h.temp_dir + "\\scanned_seed.db";
    std::error_code ec;
    fs::remove(fs::u8path(seed), ec);
    IM_CHECK_RETV(hydra::test::run_sql_on_file(h.db_path, "VACUUM INTO '" + seed + "'"), 0);
    if (!sql.empty()) IM_CHECK_RETV(hydra::test::run_sql_on_file(seed, sql), 0);
    if (before_restart) before_restart();
    const std::string seed_before = h.seed_db;
    h.seed_db = seed;
    reset_app(h);
    h.seed_db = seed_before;
    IM_CHECK_RETV(h.app->store_ready(), 0);
    IM_CHECK_RETV(h.app->library_shown_count() == rows, 0);
    return rows;
}

// restart_on_scanned_library on the library as an older Hydra left it: a
// song-list stamp row, and a charts table with no album column, which the
// open adds (store::LibraryFileKind::LacksAlbumColumn), so no row has an album.
size_t restart_on_out_of_date_library(ImGuiTestContext* ctx, Harness& h,
                                      const std::function<void()>& before_restart = {}) {
    const size_t rows = restart_on_scanned_library(
        ctx, h,
        "INSERT OR REPLACE INTO meta (key, value) VALUES ('chart_meta_version', '5');"
        "ALTER TABLE charts DROP COLUMN album;",
        before_restart);
    if (rows == 0) return 0;
    for (const auto& r : h.app->library.rows()) IM_CHECK_RETV(r.album.empty(), 0);
    return rows;
}

// Clicks `button` in the main window's child `strip` ("##scanstrip" or
// "##scandone"). By window, because the song panel has a Cancel of its own.
void click_in_strip(ImGuiTestContext* ctx, const char* strip, const char* button) {
    ImGuiWindow* w = ctx->WindowInfo((std::string("//Hydra/") + strip).c_str()).Window;
    IM_CHECK(w != nullptr);
    ctx->SetRef(w);
    ctx->ItemClick(button);
    ctx->SetRef("//Hydra");
}

bool item_disabled(ImGuiTestContext* ctx, const char* ref) {
    const ImGuiTestItemInfo info = ctx->ItemInfo(ref);
    return info.ID != 0 && (info.ItemFlags & ImGuiItemFlags_Disabled) != 0;
}

// The buttons a running scan greys.
const std::vector<const char*> kScanGreys = {"Analyze library...", "Scan library", "Stage Tour"};

// The heading of the strip's read line, which a scan held before it reads
// anything must not show.
constexpr const char* kReadingLead = "Reading songs...";

// A library an older Hydra scanned scans itself on open, with no click, and
// the scan reads the albums the old rows lacked. It fails if the open starts
// no scan, if the strip does not say what the scan is doing, or if the scan
// leaves the library out of date or without its albums.
void test_rescan_on_open(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    std::optional<ScanHold> hold;
    const size_t rows = restart_on_out_of_date_library(ctx, h, [&] { hold.emplace(); });
    if (rows == 0 || !wait_scan_held(ctx, h, *hold)) return;
    IM_CHECK_NO_RET(text_drawn(h, hydra::ui::detail::scan_folders_found_text(
                                      BackgroundJobsTestDoor::jobs(*h.app).scan_snapshot().value().folders_seen)));
    hold->release();
    if (ctx->IsError() || !wait_scan_collected(ctx, h)) return;
    IM_CHECK_NO_RET(!h.app->scan_started_by_open);
    IM_CHECK_NO_RET(h.app->library_shown_count() == rows);
    bool any_album = false;
    for (const auto& r : h.app->library.rows()) any_album = any_album || !r.album.empty();
    IM_CHECK_NO_RET(any_album);
}

// While a scan is held, nothing covers the window, the strip says what the
// job's own snapshot says, the three buttons of kScanGreys are greyed with
// the scan's sentence on hover, and a click on a row opens its song panel.
// The scan ended, the three are on again. Run for the scan a current
// library's open starts and for a clicked one. It fails if a modal covers the
// window, or if either scan leaves a button on.
void test_scan_strip(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    for (const bool by_open : {true, false}) {
        std::optional<ScanHold> hold;
        if (by_open) {
            if (restart_on_scanned_library(ctx, h, "", [&] { hold.emplace(); }) == 0) return;
        } else {
            reset_app(h);
            scan_library(ctx);
            if (ctx->IsError()) return;
            hold.emplace();
            ctx->ItemClick("Scan library");
        }
        if (!wait_scan_held(ctx, h, *hold)) return;
        IM_CHECK_NO_RET(h.app->scan_started_by_open == by_open);
        IM_CHECK_NO_RET(!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel));
        const hydra::ui::ScanProgress p = BackgroundJobsTestDoor::jobs(*h.app).scan_snapshot().value();
        IM_CHECK_NO_RET(p.phase == hydra::ui::ScanProgress::Phase::Enumerating);
        IM_CHECK_NO_RET(text_drawn(h, hydra::ui::detail::scan_folders_found_text(p.folders_seen)));
        IM_CHECK_NO_RET(!on_screen(h, kReadingLead));
        for (const char* ref : kScanGreys) {
            if (ctx->IsError()) return;
            if (!item_disabled(ctx, ref)) IM_ERRORF("\"%s\" is on while a scan runs", ref);
            // The last button's tooltip goes first, so this one is its own.
            ctx->MouseMoveToPos(ImVec2(2.0f, 2.0f));
            IM_CHECK_NO_RET(wait_until(
                ctx, [&] { return !on_screen(h, hydra::ui::AppState::kScanRunningStatus); }, 5));
            ctx->MouseMove(ref, ImGuiTestOpFlags_NoCheckHoveredId);
            IM_CHECK_NO_RET(wait_until(
                ctx, [&] { return text_drawn(h, hydra::ui::AppState::kScanRunningStatus); }, 5));
        }
        if (ctx->IsError()) return;
        open_details(ctx, 0);  // checks the panel opened on the row clicked
        if (ctx->IsError()) return;
        IM_CHECK_NO_RET(h.app->scan_running());

        hold->release();
        if (!wait_scan_collected(ctx, h)) return;
        for (const char* ref : kScanGreys)
            if (item_disabled(ctx, ref)) IM_ERRORF("\"%s\" is still greyed after the scan", ref);
        if (ctx->IsError()) return;
    }
}

// The folder window's "Scan now" and the song panel's "Rescan library" each
// start a scan; the toolbar's button is scan_library's and test_scan_strip's.
void test_scan_entries(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;

    // "Scan now" shows once the folder list changed: one of two folders is
    // removed.
    const fs::path extra = fs::u8path(h.temp_dir) / "scan_now_extra";
    std::error_code ec;
    fs::create_directories(extra, ec);
    h.app->settings.chartfolders.insert(h.app->settings.chartfolders.begin(), extra.u8string());
    ctx->Yield(2);
    ctx->ItemClick("Manage folders... (2)");
    ctx->SetRef("//Song folders");
    ctx->ItemClick("**/X");
    ctx->SetRef("//Remove folder?");
    ctx->ItemClick("Remove");
    ctx->Yield(2);
    IM_CHECK_EQ_NO_RET(h.app->settings.chartfolders.size(), size_t{1});
    if (ctx->IsError()) return;
    {
        ScanHold hold;
        ctx->SetRef("//Song folders");
        ctx->ItemClick("Scan now");
        if (!wait_scan_held(ctx, h, hold)) return;
        hold.release();
        if (!wait_scan_collected(ctx, h)) return;
    }

    // "Rescan library" shows once the open song's chart file is gone.
    const fs::path chart = scan_scratch_overrated(ctx, "scan_entries");
    if (ctx->IsError()) return;
    open_details(ctx, 0);
    if (ctx->IsError()) return;
    fs::remove(chart / "notes.mid", ec);
    IM_CHECK_RETV(wait_until(ctx, [&] {
                      return !hydra::ui::FileCheckCacheTestDoor::answer(h.app->details_ui.file_check);
                  },
                             hydra::ui::AppState::kFileCheckSeconds * 3), );
    ctx->Yield(2);
    {
        ScanHold hold;
        ctx->ItemClick("**/Rescan library");
        if (!wait_scan_held(ctx, h, hold)) return;
        hold.release();
        wait_scan_collected(ctx, h);
    }
}

// An empty library never asks for a scan while one is on its way. From the
// open's first frame until its held scan is let go, no frame draws the
// sentence; it is there once the scan has found nothing, and again after a
// scan that was cancelled. With no song folders the sentence about folders
// shows even while a scan runs. It fails if any frame between the open and its
// scan draws the sentence, or if it does not come back.
void test_scan_empty_library(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    const fs::path songs = fs::u8path(h.temp_dir) / "scan_empty_library";
    std::error_code ec;
    fs::remove_all(songs, ec);
    IM_CHECK_RETV(fs::create_directories(songs, ec), );
    // No frame has started the open's scan yet, so it reads this folder.
    h.app->settings.chartfolders = {songs.u8string()};
    const std::string sentence = hydra::ui::detail::empty_library_message(h.app->settings);
    IM_CHECK_RETV(!sentence.empty(), );
    {
        ScanHold hold;
        FrameRecorder recorder(h);
        if (!wait_scan_held(ctx, h, hold)) return;
        IM_CHECK_RETV(h.app->library.rows().empty(), );
        IM_CHECK_NO_RET(!text_drawn(h, sentence));
        IM_CHECK_NO_RET(!recorder.frames().empty());
        for (const RecordedFrame& f : recorder.frames())
            IM_CHECK_NO_RET(f.text.find(sentence) == std::string::npos);
        hold.release();
        if (ctx->IsError() || !wait_scan_collected(ctx, h)) return;
    }
    IM_CHECK_EQ_NO_RET(h.app->last_scan->charts_found, 0);
    IM_CHECK_NO_RET(text_drawn(h, sentence));
    if (ctx->IsError()) return;

    ScanHold hold;
    ctx->ItemClick("Scan library");
    if (!wait_scan_held(ctx, h, hold)) return;
    IM_CHECK_NO_RET(!text_drawn(h, sentence));
    const std::vector<std::string> folders = h.app->settings.chartfolders;
    h.app->settings.chartfolders.clear();
    const std::string no_folders = hydra::ui::detail::empty_library_message(h.app->settings);
    ctx->Yield(2);
    IM_CHECK_NO_RET(text_drawn(h, no_folders));
    h.app->settings.chartfolders = folders;
    ctx->Yield(2);
    IM_CHECK_NO_RET(!text_drawn(h, no_folders));
    click_in_strip(ctx, "##scanstrip", "Cancel");
    hold.release();
    if (ctx->IsError() || !wait_scan_collected(ctx, h)) return;
    IM_CHECK_NO_RET(h.app->last_scan->cancelled);
    IM_CHECK_NO_RET(text_drawn(h, sentence));
}

// Cancel in the strip, on the scan the app started, leaves the library's rows
// as they were, and their rescan cache stays empty, so the next scan still
// reads every chart. The scan is held before it reads anything, so the click lands on a
// scan still running. The cancelled scan's strip stays until its X is clicked.
void test_rescan_on_open_cancel(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    std::optional<ScanHold> hold;
    const size_t rows = restart_on_out_of_date_library(ctx, h, [&] { hold.emplace(); });
    if (rows == 0 || !wait_scan_held(ctx, h, *hold)) return;
    const std::vector<std::string> before = shown_paths_sorted(h);
    click_in_strip(ctx, "##scanstrip", "Cancel");
    hold->release();
    if (ctx->IsError() || !wait_scan_collected(ctx, h)) return;
    IM_CHECK_NO_RET(h.app->last_scan->cancelled);
    IM_CHECK_NO_RET(shown_paths_sorted(h) == before);
    IM_CHECK_NO_RET(!h.app->scan_started_by_open);
    IM_CHECK_NO_RET(h.app->store->chart_library_cache().empty());
    IM_CHECK_NO_RET(text_drawn(h, hydra::ui::detail::kScanCancelledText));
    if (ctx->IsError()) return;
    click_in_strip(ctx, "##scandone", "X##dismissscan");
    ctx->Yield(2);
    IM_CHECK_NO_RET(!on_screen(h, hydra::ui::detail::kScanCancelledText));
}

// How a finished scan shows. One of two scratch charts is locked against
// reading, so the scan ends with a problem: its strip holds the count and
// every problem of AppState::last_scan, outlasts the status line's fade, and
// goes with its X. The chart let go, the next scan has no problem: no strip,
// and its count is on the status line, which fades. With the library hidden
// behind the song panel a scan still ends. It fails if a problem is dropped,
// if the strip fades, or if an ordinary scan asks for a click.
void test_scan_finished(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    const hydra::GameRules& game = hydra::app::game_rules(hydra::app::GameMode::CloneHero);
    reset_app(h);
    const fs::path tier = fs::u8path(corpus::root()) / "common" / "IB24" / "T1";
    const fs::path songs = fs::u8path(h.temp_dir) / "scan_finished";
    fs::remove_all(songs);
    fs::create_directories(songs);
    fs::copy(tier / "Allister - Overrated", songs / "locked", fs::copy_options::recursive);
    fs::copy(tier / "Hawthorne Heights - Saying Sorry", songs / "open", fs::copy_options::recursive);
    const int fade_frames = static_cast<int>(hydra::ui::AppState::kStatusFadeSeconds /
                                             ImGui::GetIO().DeltaTime) + 2;
    {
        const std::unique_ptr<std::FILE, int (*)(std::FILE*)> lock(
            _wfsopen((songs / "locked" / "notes.mid").c_str(), L"rb", _SH_DENYRW), &std::fclose);
        IM_CHECK_RETV(lock != nullptr, );
        h.app->settings.chartfolders = {songs.u8string()};
        // The open's own scan greys the button until it ends. It reads this
        // folder too, as no frame has started it yet.
        if (!wait_scan_collected(ctx, h)) return;
        ctx->ItemClick("Scan library");
        if (!wait_scan_collected(ctx, h)) return;
        const hydra::ui::ScanProgress done = *h.app->last_scan;
        IM_CHECK_RETV(!done.errors.empty(), );
        IM_CHECK_EQ_NO_RET(static_cast<size_t>(done.charts_found), h.app->library.rows().size());
        IM_CHECK_NO_RET(done.charts_found > 0);
        ctx->Yield(fade_frames);
        IM_CHECK_NO_RET(text_drawn(h, hydra::ui::detail::scan_done_text(done.charts_found, game)));
        IM_CHECK_NO_RET(text_drawn(h, hydra::ui::detail::scan_problems_text(
                                          static_cast<int64_t>(done.errors.size()))));
        for (const std::string& e : done.errors) IM_CHECK_NO_RET(text_drawn(h, e));
        if (ctx->IsError()) return;
        click_in_strip(ctx, "##scandone", "X##dismissscan");
        ctx->Yield(2);
        IM_CHECK_NO_RET(!on_screen(h, hydra::ui::detail::scan_problems_text(
                                          static_cast<int64_t>(done.errors.size()))));
        if (ctx->IsError()) return;
    }

    ctx->ItemClick("Scan library");
    if (!wait_scan_collected(ctx, h)) return;
    IM_CHECK_NO_RET(h.app->last_scan->errors.empty());
    IM_CHECK_EQ_NO_RET(static_cast<size_t>(h.app->last_scan->charts_found), h.app->library.rows().size());
    const std::string news = hydra::ui::detail::scan_done_text(h.app->last_scan->charts_found, game);
    IM_CHECK_NO_RET(h.app->status_message() == news && !h.app->status_is_problem());
    IM_CHECK_NO_RET(text_drawn(h, news));
    IM_CHECK_NO_RET(!ctx->ItemExists("**/X##dismissscan"));
    ctx->Yield(fade_frames);
    // The app keeps the message after it fades, so only the drawn text says
    // that it went.
    IM_CHECK_NO_RET(!text_drawn(h, news));

    if (ctx->IsError()) return;
    open_details(ctx, 0);
    if (ctx->IsError()) return;
    hydra::ui::remember_library_hidden(true);
    ctx->Yield(2);
    ctx->SetRef("//Hydra");
    h.app->last_scan.reset();  // so the wait sees only this scan's end
    ctx->ItemClick("Scan library");
    wait_scan_collected(ctx, h);
    hydra::ui::remember_library_hidden(false);
}

// Prints every text the plan's "What you will see" table names, from the
// testdata/input library, one line each, so a person can read them. Each is
// taken from the screen's own function and, where the screen holds it at that
// moment, checked to be there.
void test_scan_screens_printed(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    const hydra::GameRules& game = hydra::app::game_rules(hydra::app::GameMode::CloneHero);
    const auto print = [](const char* when, const std::string& text) {
        std::fprintf(stderr, "scan screen | %s | %s\n", when, text.c_str());
    };
    const auto print_shown = [&](const char* when, const std::string& text) {
        print(when, text);
        IM_CHECK_NO_RET(text_drawn(h, text));
    };
    const auto print_greyed = [&](const char* ref) {
        print(ref, item_disabled(ctx, ref) ? "greyed" : "on");
    };

    // Opening a library an older version scanned.
    std::optional<ScanHold> hold;
    if (restart_on_out_of_date_library(ctx, h, [&] { hold.emplace(); }) == 0) return;
    if (!wait_scan_held(ctx, h, *hold)) return;
    print_shown("open, older version",
                hydra::ui::detail::scan_strip_line(BackgroundJobsTestDoor::jobs(*h.app).scan_snapshot().value(), game));
    hold->release();
    if (ctx->IsError() || !wait_scan_collected(ctx, h)) return;

    // Opening a current library.
    if (restart_on_scanned_library(ctx, h, "", [&] { hold.emplace(); }) == 0) return;
    if (!wait_scan_held(ctx, h, *hold)) return;
    const std::string charts = hydra::group_thousands(static_cast<int64_t>(h.app->library.rows().size()));
    print("rows listed before the scan", charts);
    print_shown("open, folders",
                hydra::ui::detail::scan_strip_line(BackgroundJobsTestDoor::jobs(*h.app).scan_snapshot().value(), game));
    for (const char* ref : kScanGreys) print_greyed(ref);
    ctx->MouseMove("Scan library", ImGuiTestOpFlags_NoCheckHoveredId);
    IM_CHECK_NO_RET(wait_until(
        ctx, [&] { return text_drawn(h, hydra::ui::AppState::kScanRunningStatus); }, 5));
    print_shown("hover on a greyed button", hydra::ui::AppState::kScanRunningStatus);
    hold->release();
    if (ctx->IsError() || !wait_scan_collected(ctx, h)) return;
    print_shown("scan ended, no problem", hydra::ui::detail::scan_done_text(h.app->last_scan->charts_found, game));
    // The finished scan's own counts, through the strip's function: what the
    // strip held at the last read and while it wrote.
    hydra::ui::ScanProgress p = *h.app->last_scan;
    p.phase = hydra::ui::ScanProgress::Phase::Reading;
    print("reading, at the last chart", hydra::ui::detail::scan_strip_line(p, game));
    print("under the bar", hydra::ui::detail::scan_reused_text(p.charts_cached));
    p.phase = hydra::ui::ScanProgress::Phase::Writing;
    print("writing", hydra::ui::detail::scan_strip_line(p, game));
    for (const char* ref : kScanGreys) print_greyed(ref);
    print("rows listed after the scan",
          hydra::group_thousands(static_cast<int64_t>(h.app->library.rows().size())));

    // The confirm box, open when a scan starts, and the cancelled scan.
    if (ctx->IsError()) return;
    ctx->ItemClick("Analyze library...");
    ctx->Yield(2);
    hold.emplace();
    h.app->request_scan = true;
    if (!wait_scan_held(ctx, h, *hold)) return;
    const bool start_greyed = item_disabled(ctx, "//Analyze library/Start analyzing");
    print("the confirm's Start analyzing", start_greyed ? "greyed" : "on");
    IM_CHECK_NO_RET(start_greyed);
    if (ctx->IsError()) return;
    ctx->ItemClick("//Analyze library/Cancel");
    ctx->Yield(2);
    // The path report window's Analyze reads this.
    print("the path report window's Analyze", hydra::ui::path_report_input(*h.app).can_analyze ? "on" : "greyed");
    click_in_strip(ctx, "##scanstrip", "Cancel");
    hold->release();
    if (ctx->IsError() || !wait_scan_collected(ctx, h)) return;
    print_shown("scan cancelled", hydra::ui::detail::kScanCancelledText);

    // The path report's question, asked during a scan and again at its end.
    if (ctx->IsError()) return;
    hold.emplace();
    ctx->ItemClick("Scan library");
    if (!wait_scan_held(ctx, h, *hold)) return;
    h.app->report_confirm_above = 0;
    h.app->request_path_report();
    IM_CHECK_NO_RET(h.app->path_report_awaits_confirm());
    print("the report's question during the scan", h.app->batch_question(h.app->batch_redo));
    hold->release();
    if (!wait_scan_collected(ctx, h)) return;
    IM_CHECK_NO_RET(h.app->path_report_awaits_confirm());
    print("the report's question after the scan", h.app->batch_question(h.app->batch_redo));
    h.app->close_path_report();
}

// Whether any_job_running and store_in_use both read `expected`. When one
// does not, the test fails with a line naming `when` and what each read.
bool both_answers_are(bool any_job_running, bool store_in_use, bool expected, const char* when) {
    if (any_job_running == expected && store_in_use == expected) return true;
    IM_ERRORF("%s both answers should be %s: any_job_running() is %s, store_in_use() is %s", when,
              expected ? "true" : "false", any_job_running ? "true" : "false",
              store_in_use ? "true" : "false");
    return false;
}

// Whether a job that works on screen without reading the store (the update
// check and download) reads true in any_job_running and false in store_in_use.
bool answers_for_unused_store_job(const hydra::ui::AppState& app, const char* when) {
    const bool any_job_running = app.any_job_running();
    const bool store_in_use = app.store_in_use();
    if (any_job_running && !store_in_use) return true;
    IM_ERRORF("%s any_job_running() should be true and store_in_use() false: they are %s and %s",
              when, any_job_running ? "true" : "false", store_in_use ? "true" : "false");
    return false;
}

// Checks, frame by frame, that both answers read true while the job `at_work`
// asks about works: for a few frames while the test holds it, then from
// `let_go` until it ends. A job ends on its own thread, so a frame counts
// only when the job still works after both answers were read. False when the
// test must stop.
bool answers_true_while_working(ImGuiTestContext* ctx, const char* job,
                                const std::function<bool()>& at_work,
                                const std::function<void()>& let_go) {
    const hydra::ui::AppState& app = *harness(ctx).app;
    const std::string when = std::string("While the ") + job + " works,";
    const auto frame_agrees = [&] {
        const bool any_job_running = app.any_job_running();
        const bool store_in_use = app.store_in_use();
        return !at_work() || both_answers_are(any_job_running, store_in_use, true, when.c_str());
    };
    for (int frame = 0; frame < 3; ++frame) {
        IM_CHECK_RETV(at_work(), false);  // the test's hold keeps it working
        if (!frame_agrees()) return false;
        ctx->Yield();
    }
    let_go();
    bool agreed = true;
    const bool ended = wait_until(ctx, [&] {
        agreed = frame_agrees();
        return !agreed || !at_work();
    }, 60);
    if (!agreed) return false;
    IM_CHECK_RETV(ended, false);
    return true;
}

// Checks that both answers read false for a few frames with no job left.
bool answers_false_when_idle(ImGuiTestContext* ctx, const char* when) {
    const hydra::ui::AppState& app = *harness(ctx).app;
    for (int frame = 0; frame < 3; ++frame) {
        if (!both_answers_are(app.any_job_running(), app.store_in_use(), false, when)) return false;
        ctx->Yield();
    }
    return true;
}

// any_job_running and store_in_use read one list of jobs
// (AppState::background_jobs). A scan, a batch, the batch's path report and a
// song click each run alone here, held by the test's gates, so a job missing
// from either answer has no other job to hide behind. The scan the open asks
// for ends before the first of them.
void test_job_answers(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    // One small folder of the corpus, so the batch is short. No frame has
    // started the open's scan yet, so it reads this folder.
    h.app->settings.chartfolders = {
        (fs::u8path(corpus::root()) / "common" / "IB24" / "T1").u8string()};
    if (!wait_scan_collected(ctx, h)) return;
    if (!answers_false_when_idle(ctx, "After the open's scan is collected,")) return;

    {
        // The click's own scan: the hold counts only scans made after it.
        ScanHold hold;
        ctx->ItemClick("Scan library");
        IM_CHECK_RETV(wait_until(ctx, [&] { return hold.held() == 1; }, 30), );
        if (!answers_true_while_working(
                ctx, "scan",
                [&] { return BackgroundJobsTestDoor::jobs(*h.app).working(JobKind::Scan); },
                [&] { hold.release(); }))
            return;
    }
    if (!wait_scan_collected(ctx, h)) return;
    IM_CHECK_RETV(!h.app->library.rows().empty(), );
    // The scan's news goes now: left to fade, it could move the library under
    // the row click below.
    h.app->dismiss_status();
    if (!answers_false_when_idle(ctx, "After the clicked scan is collected,")) return;

    {
        // The finished batch starts its path report by itself. Holding the
        // report keeps the two jobs apart.
        ReportHold report_hold;
        BatchGate gate;
        start_library_batch(ctx);
        IM_CHECK_RETV(wait_until(ctx, [&] { return gate.started() >= 1; }, 30), );
        if (!answers_true_while_working(
                ctx, "batch",
                [&] { return BackgroundJobsTestDoor::jobs(*h.app).working(JobKind::Batch); },
                [&] { gate.allow(INT_MAX); }))
            return;
        IM_CHECK_RETV(wait_until(ctx, [&] { return BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Report); }, 30), );
        if (!answers_true_while_working(
                ctx, "path report",
                [&] { return BackgroundJobsTestDoor::jobs(*h.app).working(JobKind::Report); },
                [&] { report_hold.release(); }))
            return;
    }
    IM_CHECK_RETV(wait_until(ctx, [&] { return !BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Report); }, 30), );
    dismiss_done(ctx);  // lets the batch go
    if (ctx->IsError()) return;
    if (!answers_false_when_idle(ctx, "After the batch and its report are collected,")) return;

    {
        ViewGate gate;
        open_details(ctx, 0);
        if (ctx->IsError()) return;
        // The panel first shows the tab the test before this one left
        // selected. When that was the Preview, its load counts as a job of
        // its own, so it goes before the click's job is looked at alone.
        ctx->Yield(2);
        if (h.app->preview) h.app->preview->close();
        IM_CHECK_RETV(wait_until(ctx, [&] { return gate.started() >= 1; }, 30), );
        if (!answers_true_while_working(
                ctx, "song click",
                [&] { return BackgroundJobsTestDoor::jobs(*h.app).working(JobKind::View); },
                [&] { gate.open(); }))
            return;
    }
    IM_CHECK_RETV(wait_until(ctx, [&] { return h.app->view_settled(); }, 30), );
    answers_false_when_idle(ctx, "After the song click is collected,");
}

// D266 (user ruling "Refuse, like on open"): a click on Scan library with a
// chart folder that cannot be read starts no scan, shows no scan strip, keeps
// the library and its saved results, and the status line names the folder.
// D268 ("Its own sentence"): the line is the manual scan's, not the open's.
void test_scan_missing_folder(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    open_details(ctx, 0);  // its analysis saves one result
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->store->holds_any_record(); }, 60));
    const int64_t records = hydra::store::RecordStoreTestDoor::record_count(*h.app->store);
    const size_t rows = h.app->library_shown_count();

    const std::string missing = h.temp_dir + "\\scan_missing_folder";
    std::error_code ec;
    fs::remove_all(fs::u8path(missing), ec);
    IM_CHECK_NO_RET(!fs::exists(fs::u8path(missing)));
    h.app->settings.chartfolders.push_back(missing);

    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    IM_CHECK_NO_RET((ctx->ItemInfo("Scan library").ItemFlags & ImGuiItemFlags_Disabled) == 0);
    if (ctx->IsError()) return;
    ctx->ItemClick("Scan library");
    ctx->Yield(2);
    IM_CHECK_NO_RET(!BackgroundJobsTestDoor::jobs(*h.app).held(JobKind::Scan));
    IM_CHECK_NO_RET(h.app->status_is_problem());
    const std::string notice =
        hydra::app::library_scan_blocked_notice(missing, hydra::app::ScanAsker::User);
    IM_CHECK_NO_RET(h.app->status_message() == notice);
    IM_CHECK_NO_RET(text_drawn(h, notice));
    IM_CHECK_NO_RET(h.app->library_shown_count() == rows);
    IM_CHECK_NO_RET(hydra::store::RecordStoreTestDoor::record_count(*h.app->store) == records);
}

// ---- the version bar ----------------------------------------------------------
// The bar D260 rules on.
// The update check and the download are Hydra's real network code, run
// against GitHub's saved files replayed on this PC (tests/update_replay.h).
// No step reaches the installer start.

std::string running_version_text() {
    return hydra::core::version_text(hydra::core::running_version());
}

// True when ui::update_folder() lies inside `temp`, the scratch temp folder.
// Every AppState start deletes that folder, so no AppState is built unless
// this holds.
bool update_folder_is_scratch(const update_fixtures::ScopedTempFolder& temp) {
    return hydra::same_folder(hydra::ui::update_folder(),
                              hydra::join_folder(temp.folder(), "HydraDeluxe-update"));
}

// What the version bar test stands on, besides the scratch temp folder it is
// given: GitHub replayed on this PC, the pretend-installed switch once the
// test sets it, and the launcher guard. The release reply, the installer, its
// signature and Hydra's built-in release key are all real.
//
// Two stand-ins remain. The address: GitHubReplay sends GitHub's addresses to
// the local server, and any other address throws (net::set_address_map_for_test).
// And "installed": AppState runs no check unless the build counts as
// installed, and a test build never does, so the test sets the switch itself
// where it needs a check.
//
// The harness's "no network" fetcher and downloader would answer before the
// address map does, so they are cleared for this test's length; the map now
// guards the network. The launcher seam is a guard, not a stand-in: no test
// may start an installer, so it counts any call and throws, and the test
// requires the count is zero.
//
// Make it after reset_app, which installs the harness's fetcher and
// downloader. Its destructor drops the app first, so no job of it calls a
// seam that is gone.
struct UpdateSeams {
    Harness& h;
    const update_fixtures::ScopedTempFolder& temp;
    std::optional<ScopedHook> installed;  // set by the test where it needs a check
    ScopedHook no_fetcher;
    ScopedHook no_downloader;
    std::optional<update_fixtures::GitHubReplay> replay;  // rebuilt by serve_fresh
    std::atomic<int> launcher_calls{0};
    ScopedHook launcher;

    UpdateSeams(Harness& harness_, const update_fixtures::ScopedTempFolder& temp_,
                const std::string& reply)
        : h(harness_),
          temp(temp_),
          no_fetcher(hydra::net::set_fetcher, hydra::net::Fetcher{}),
          no_downloader(hydra::net::set_downloader, hydra::net::Downloader{}),
          launcher(hydra::ui::set_launcher_for_test,
                   [this](const std::string& installer,
                          const std::string&) -> hydra::ui::InstallerEnded {
                       ++launcher_calls;
                       throw std::logic_error("a test reached the installer start, for " + installer +
                                              "; no test may start an installer");
                   }) {
        replay.emplace(reply);
    }
    ~UpdateSeams() { h.app.reset(); }
    UpdateSeams(const UpdateSeams&) = delete;
    UpdateSeams& operator=(const UpdateSeams&) = delete;

    // The check's address answers `reply` from the next request on. The
    // installer and signature routes stay, so `reply` must name the saved
    // release's assets (the saved reply, or real_reply_at of a tag).
    void serve(const std::string& reply) {
        replay->server().set_route(replay->check_route(), "200 OK", reply);
    }

    // Holds the check's reply after its headers until release_check.
    void hold_check() { replay->server().pause(replay->check_route(), 0); }
    void release_check() { replay->server().release(replay->check_route()); }

    // Holds the installer's download after its first byte. Nothing in this
    // test releases it, so the download never ends and no installer start
    // can come.
    void hold_download() { replay->server().pause(replay->installer_route(), 1); }
    bool download_held() { return replay->server().held(replay->installer_route()); }

    // Stops the server while the address map stays, so the check is really
    // refused, as by a server that is down.
    void go_down() { replay->stop(); }

    // A new server, serving `reply`, in place of a stopped one. The app goes
    // first, so no job of it is asking the old server.
    void serve_fresh(const std::string& reply) {
        h.app.reset();
        replay.reset();
        replay.emplace(reply);
    }
};

// A new start of Hydra on the same INI and database, as closing and opening
// it again would be. `edit`, when given, changes the INI before the start
// reads it. The start stops first unless update_folder() is inside the
// scratch temp folder.
void restart_app(UpdateSeams& seams, const std::function<void(hydra::app::Settings&)>& edit) {
    Harness& h = seams.h;
    h.app.reset();
    if (edit) {
        hydra::app::Settings s = hydra::app::Settings::load_file(h.ini_path);
        edit(s);
        IM_CHECK_NO_RET(s.save_file(h.ini_path));
    }
    IM_CHECK(update_folder_is_scratch(seams.temp));
    start_app(h);
    h.app->set_render_device(h.device.Get(), h.context.Get());
    h.app->wait_store_open();
    IM_CHECK_NO_RET(!h.app->store_open_failed());
}

// The version bar across the top of the window, criteria B1 to B7 of
// docs/superpowers/plans/2026-10-23-update-check-on-launch.md (removed; git show 444631e6:docs/superpowers/plans/2026-10-23-update-check-on-launch.md).
// Every check that needs a check to run starts the app again, as a user would.
void test_version_bar(ImGuiTestContext* ctx) {
    using Phase = hydra::ui::UpdateState::Phase;
    using Dot = hydra::ui::VersionBarStatus::Dot;
    using hydra::app::Settings;
    Harness& h = harness(ctx);
    // Before the first AppState of this test: every start deletes
    // update_folder(), which must lie inside the scratch temp folder.
    const update_fixtures::ScopedTempFolder temp("uitest_version_bar");
    IM_CHECK(update_folder_is_scratch(temp));
    reset_app(h);
    // The newer release: the saved real reply with only its tag changed.
    const std::string newer = "9.9.9";
    UpdateSeams seams(h, temp, update_fixtures::real_reply_at("v" + newer));
    auto phase_is = [&](Phase phase) { return h.app && h.app->update.phase == phase; };
    auto dot_is = [&](Dot dot) { return h.app && h.app->version_bar_status().dot == dot; };
    const std::string running = running_version_text();
    // The app's name and a version as the bar reads them (core::named_version).
    const std::string named_running = hydra::core::named_version(hydra::core::running_version());
    const std::string named_release =
        hydra::core::named_version(*hydra::core::parse_version(newer));
    const std::string name = hydra::core::named_version(hydra::core::running_version());

    // B4: a copy the installer didn't put in place never checks, and says so.
    // A test build is not that copy, so with no switch set the registry check
    // itself says so.
    IM_CHECK_NO_RET(!hydra::app::installed_by_setup());
    if (ctx->IsError()) return;
    restart_app(seams, {});
    if (ctx->IsError()) return;
    bool ever_running = false;
    for (int i = 0; i < 5; ++i) {
        ever_running = ever_running || h.app->update_check_running();
        ctx->Yield();
    }
    IM_CHECK_NO_RET(!ever_running);
    const std::string not_installed = hydra::ui::kOnlyInstalledChecksText;
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, not_installed); }, 5));
    IM_CHECK_NO_RET(dot_is(Dot::Neutral));

    // B1: the bar is the window's first row, at the window padding and above
    // the toolbar, and its name is plain text: a click on it changes nothing.
    if (ctx->IsError()) return;
    ImGuiWindow* const bar = ctx->WindowInfo("//Hydra/##versionbar").Window;
    ImGuiWindow* const main = ctx->GetWindowByRef("//Hydra");
    IM_CHECK_NO_RET(bar != nullptr);
    IM_CHECK_NO_RET(main != nullptr);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(on_screen(h, name));
    const std::string manage =
        "//Hydra/Manage folders... (" + std::to_string(h.app->settings.chartfolders.size()) + ")";
    if (ctx->IsError()) return;
    const ImRect manage_rect = ctx->ItemInfo(manage.c_str()).RectFull;
    IM_CHECK_NO_RET(bar->Pos.x == main->Pos.x + main->WindowPadding.x);
    IM_CHECK_NO_RET(bar->Pos.y < manage_rect.Min.y);
    {
        const std::string text = visible_text(h);
        IM_CHECK_NO_RET(text.find(name) < text.find("Manage folders..."));
    }
    const Phase phase_before = h.app->update.phase;
    const hydra::ui::VersionBarStatus before = h.app->version_bar_status();
    if (ctx->IsError()) return;
    ctx->MouseMoveToPos(ImVec2(bar->Pos.x + bar->WindowPadding.x + hydra::ui::px(10),
                               bar->Pos.y + bar->Size.y * 0.5f));
    ctx->MouseClick(0);
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->update.phase == phase_before);
    IM_CHECK_NO_RET(h.app->version_bar_status().text == before.text);
    IM_CHECK_NO_RET(h.app->version_bar_status().dimmed == before.dimmed);
    IM_CHECK_NO_RET(ctx->UiContext->OpenPopupStack.Size == 0);
    // The installed exe: AppState checks only for it.
    seams.installed.emplace(hydra::app::set_installed_for_test, std::optional<bool>(true));

    // B2: with the latest release at the running version, the bar says
    // Checking for updates... while the check runs, then Up to date; nothing
    // about updates shows anywhere else.
    seams.serve(update_fixtures::real_reply_at("v" + running));
    seams.hold_check();
    if (ctx->IsError()) return;
    restart_app(seams, {});
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(h.app->update_check_running());
    if (ctx->IsError()) return;
    // The held check is a running job that never reads the store. No frame has
    // drawn since the start, so the open's scan, which does, has not started.
    if (!answers_for_unused_store_job(*h.app, "While the update check is held,")) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, hydra::ui::kCheckingForUpdatesText); }, 5));
    IM_CHECK_NO_RET(dot_is(Dot::Neutral));
    seams.release_check();
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, hydra::ui::kUpToDateText); }, 10));
    IM_CHECK_NO_RET(dot_is(Dot::UpToDate));
    IM_CHECK_NO_RET(phase_is(Phase::None));
    IM_CHECK_NO_RET(!on_screen(h, named_running + " is the latest version."));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/OK##update"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Update##update"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(screenshot(ctx, "versionbar-uptodate.png"));

    // B3: the offer, its three buttons, and the notes on hover of the
    // sentence, which ends just left of the Update button. The notes are the
    // ones the check found (UpdateState::found). The check reads them one
    // paragraph at a time, so it never depends on how line breaks are spelled:
    // the screen text writes them its own way (LogRenderedText in
    // third_party/imgui/imgui.cpp). Every paragraph is checked at each step,
    // so a tooltip that draws only part of the notes, or leaves part behind,
    // fails too.
    auto notes_show_on_hover = [&] {
        IM_CHECK_NO_RET(h.app->update.found.has_value());
        if (ctx->IsError()) return;
        std::vector<std::string> paragraphs;
        for (std::string piece : split_on(h.app->update.found->notes, "\n")) {
            if (!piece.empty() && piece.back() == '\r') piece.pop_back();
            if (!piece.empty()) paragraphs.push_back(piece);
        }
        IM_CHECK_NO_RET(!paragraphs.empty());
        if (ctx->IsError()) return;
        auto all_shown = [&] {
            return std::all_of(paragraphs.begin(), paragraphs.end(),
                               [&](const std::string& p) { return on_screen(h, p); });
        };
        auto none_shown = [&] {
            return std::none_of(paragraphs.begin(), paragraphs.end(),
                                [&](const std::string& p) { return on_screen(h, p); });
        };
        const ImRect update_rect = ctx->ItemInfo("**/Update##update").RectFull;
        IM_CHECK_NO_RET(none_shown());
        if (ctx->IsError()) return;
        ctx->MouseMoveToPos(ImVec2(update_rect.Min.x - ImGui::GetStyle().ItemSpacing.x - hydra::ui::px(10),
                                   update_rect.GetCenter().y));
        IM_CHECK_NO_RET(wait_until(ctx, all_shown, 5));
        if (ctx->IsError()) return;
        ctx->MouseMoveToPos(ImVec2(update_rect.Max.x + hydra::ui::px(40), update_rect.GetCenter().y));
        IM_CHECK_NO_RET(wait_until(ctx, none_shown, 5));
    };
    seams.serve(update_fixtures::real_reply_at("v" + newer));
    if (ctx->IsError()) return;
    restart_app(seams, {});
    if (ctx->IsError()) return;
    const std::string offer = named_release + " is available.";
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, offer); }, 10));
    IM_CHECK_NO_RET(phase_is(Phase::Offered));
    IM_CHECK_NO_RET(dot_is(Dot::Available));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Update##update"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Skip this version"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Later"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(screenshot(ctx, "versionbar-offer.png"));
    if (ctx->IsError()) return;
    notes_show_on_hover();

    // B3: after Later the bar keeps the sentence, its notes and its Update
    // button; Skip this version and Later are gone.
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Later");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return phase_is(Phase::None) && !ctx->ItemExists("**/Later"); }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Skip this version"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Update##update"));
    IM_CHECK_NO_RET(on_screen(h, offer));
    IM_CHECK_NO_RET(dot_is(Dot::Available));
    if (ctx->IsError()) return;
    notes_show_on_hover();

    // B7: the resting bar's Update downloads with a Cancel button, and Skip
    // this version is gone meanwhile. The download is held part-way, so it
    // never ends; Cancel brings the offer and its three buttons back, and
    // leaves no file. This start's own scan uses the store until it ends, so it
    // goes first: the held download is then looked at alone.
    if (ctx->IsError() || !wait_scan_collected(ctx, h)) return;
    seams.hold_download();
    ctx->ItemClick("**/Update##update");
    const std::string downloading = "Downloading " + named_release + "...";
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, downloading); }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Cancel##update"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Skip this version"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return seams.download_held(); }, 10));
    // The held download is a running job that never reads the store.
    if (!answers_for_unused_store_job(*h.app, "While the update download is held,")) return;
    IM_CHECK_NO_RET(phase_is(Phase::Downloading));
    IM_CHECK_NO_RET(on_screen(h, downloading));
    IM_CHECK_NO_RET(h.app->update.release.has_value());
    if (ctx->IsError()) return;
    const std::string installer = hydra::join_folder(
        hydra::ui::update_folder(), hydra::ui::update_installer_name(*h.app->update.release));
    ctx->ItemClick("**/Cancel##update");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return phase_is(Phase::Offered) && on_screen(h, offer); }, 10));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Update##update"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Skip this version"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Later"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Cancel##update"));
    IM_CHECK_NO_RET(!on_screen(h, downloading));
    IM_CHECK_NO_RET(!hydra::file_exists_utf8(installer + ".part"));
    IM_CHECK_NO_RET(!hydra::file_exists_utf8(installer));

    // B3: Skip this version, from that offer, and the next start names the
    // release, marked Skipped., with no buttons.
    if (ctx->IsError()) return;
    ctx->ItemClick("**/Skip this version");
    IM_CHECK_NO_RET(wait_until(ctx, [&] {
        return phase_is(Phase::None) && !ctx->ItemExists("**/Skip this version");
    }, 5));
    IM_CHECK_NO_RET(Settings::load_file(h.ini_path).skipped_update_version == newer);
    if (ctx->IsError()) return;
    restart_app(seams, {});
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !h.app->update_check_running() && on_screen(h, offer); }, 10));
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(phase_is(Phase::None));
    IM_CHECK_NO_RET(on_screen(h, hydra::ui::kSkippedText));
    IM_CHECK_NO_RET(dot_is(Dot::Available));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Update##update"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Skip this version"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Later"));

    // B5: a start-up check that fails says so, with the job's plain_error
    // sentence dimmed after it, and no buttons. The failure is real: the
    // server is down, so the check's connection is refused. The sentence is
    // plain_error of the error Hydra's transport throws for the check's
    // address as it answers now.
    seams.go_down();
    std::string reason;
    try {
        (void)hydra::net::http_get(hydra::ui::kLatestReleaseUrl, nullptr, hydra::NetService::GitHub);
    } catch (const std::exception& e) {
        reason = hydra::app::plain_error(e);
    }
    IM_CHECK_NO_RET(!reason.empty());
    if (ctx->IsError()) return;
    restart_app(seams, {});
    if (ctx->IsError()) return;
    const std::string could_not = hydra::ui::kCouldNotCheckText;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, could_not); }, 10));
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(h.app->update.check_error == reason);
    IM_CHECK_NO_RET(on_screen(h, reason));
    IM_CHECK_NO_RET(dot_is(Dot::Neutral));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Later"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Update##update"));

    // B6: the Analysis settings panel is back to its three groups and Reset to
    // defaults; nothing in it is about updates.
    if (ctx->IsError()) return;
    open_settings_panel(ctx);
    if (ctx->IsError()) return;
    ctx->Yield(2);
    IM_CHECK_NO_RET(!on_screen(h, "Check for updates"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(!ctx->ItemExists("**/Check now"));
    IM_CHECK_NO_RET(on_screen(h, "Clone Hero rules"));
    IM_CHECK_NO_RET(on_screen(h, "Paths kept"));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Reset to defaults"));
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
    if (ctx->IsError()) return;

    // B6: with a batch holding the settings, the lock line still shows.
    scan_library(ctx);
    if (ctx->IsError()) return;
    {
        BatchGate gate;
        h.app->start_batch(false);
        IM_CHECK_NO_RET(wait_until(ctx, [&] { return gate.started() >= 1; }, 30));
        if (ctx->IsError()) return;
        open_settings_panel(ctx);
        if (ctx->IsError()) return;
        IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, hydra::ui::detail::kSettingsLockedText); }, 5));
        if (ctx->IsError()) return;
        IM_CHECK_NO_RET(item_disabled(ctx, "**/##prodrums"));
        if (ctx->IsError()) return;
        close_settings_and_stop_batch(ctx);
    }
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !jobs_busy(h); }, 120));

    // B7: the first start after a version change says so in
    // the bar, and OK gives way to the offer the start-up check found. The
    // server B5 stopped gives way to a new one.
    if (ctx->IsError()) return;
    seams.serve_fresh(update_fixtures::real_reply_at("v" + newer));
    restart_app(seams, [](Settings& s) {
        s.last_run_version = "0.0.1";
        s.skipped_update_version.clear();
    });
    if (ctx->IsError()) return;
    const std::string updated = "Updated to " + named_running + ".";
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, updated); }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !h.app->update_check_running(); }, 10));
    if (ctx->IsError()) return;
    ctx->ItemClick("**/OK##update");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, offer) && !on_screen(h, updated); }, 5));
    IM_CHECK_NO_RET(phase_is(Phase::Offered));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Update##update"));

    // B7: with nothing newer, OK gives the bar back to Up to date, and
    // the next start shows no note.
    seams.serve(update_fixtures::real_reply_at("v" + running));
    if (ctx->IsError()) return;
    // The same start is the one-time Safe paths switch's (turn_safe_paths_on_once):
    // a file an off-by-default release saved with Safe paths off comes back on,
    // and the file keeps it.
    IM_CHECK_NO_RET(hydra::core::is_newer_version(hydra::app::kLastSafePathsOffRelease,
                                                  *hydra::core::parse_version("0.0.1")));
    restart_app(seams, [](Settings& s) {
        s.last_run_version = "0.0.1";
        s.safe_paths = false;
    });
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, updated); }, 5));
    IM_CHECK_NO_RET(Settings::load_file(h.ini_path).last_run_version == running);
    IM_CHECK_NO_RET(h.app->settings.safe_paths);
    IM_CHECK_NO_RET(Settings::load_file(h.ini_path).safe_paths);
    if (ctx->IsError()) return;
    ctx->ItemClick("**/OK##update");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return phase_is(Phase::None) && !on_screen(h, updated); }, 5));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, hydra::ui::kUpToDateText); }, 10));
    if (ctx->IsError()) return;
    // A start at the running version again: the switch has fired for this
    // file, so the user's own untick, made after it, stays.
    restart_app(seams, [](Settings& s) { s.safe_paths = false; });
    if (ctx->IsError()) return;
    ctx->Yield(3);
    IM_CHECK_NO_RET(phase_is(Phase::None));
    IM_CHECK_NO_RET(!on_screen(h, updated));
    IM_CHECK_NO_RET(!h.app->settings.safe_paths);
    IM_CHECK_NO_RET(!Settings::load_file(h.ini_path).safe_paths);
    IM_CHECK_NO_RET(seams.launcher_calls.load() == 0);
}

// Clicks the "Search tips" link, checks the popup lists every
// app::search_tips() entry and `note`, closes it with Escape and lets two
// frames draw. False when the test must stop there; a failed check that lets
// the test go on still returns true.
bool search_tips_popup_round_trip(ImGuiTestContext* ctx, const std::string& note) {
    Harness& h = harness(ctx);
    ctx->ItemClick("**/Search tips##searchtips");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return on_screen(h, note); }, 5));
    for (const hydra::app::SearchTip& tip : hydra::app::search_tips()) {
        IM_CHECK_NO_RET(on_screen(h, std::string(tip.example)));
        IM_CHECK_NO_RET(on_screen(h, std::string(tip.meaning)));
    }
    IM_CHECK_NO_RET(on_screen(h, note));
    if (ctx->IsError()) return false;
    ctx->KeyPress(ImGuiKey_Escape);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !on_screen(h, note); }, 5));
    if (ctx->IsError()) return false;
    ctx->Yield(2);
    return true;
}

// Decision 10 of docs/superpowers/plans/2026-10-24-album-search.md (removed; git show 444631e6:docs/superpowers/plans/2026-10-24-album-search.md):
// one short line and a "Search tips" link under the search box, and a popup listing every
// app::search_tips() entry, at the full width and with a song open.
void test_library_search_tips(ImGuiTestContext* ctx) {
    Harness& h = harness(ctx);
    reset_app(h);
    scan_library(ctx);
    if (ctx->IsError()) return;
    ctx->SetRef("//Hydra");
    const std::string note(hydra::app::search_tips_note());

    // The empty box shows its placeholder and no hint line.
    IM_CHECK_NO_RET(on_screen(h, hydra::app::html::search_hint({"song", "artist", "album", "charter", "folder"})));
    IM_CHECK_NO_RET(!on_screen(h, "Narrow with"));
    IM_CHECK_NO_RET(on_screen(h, hydra::ui::detail::kSearchLineText));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Search tips##searchtips"));
    IM_CHECK_NO_RET(!on_screen(h, note));

    // The link opens the popup over a typed search; Escape closes it and
    // leaves the search as it was.
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "chair");
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return h.app->search == "chair"; }, 5));
    if (ctx->IsError()) return;
    if (!search_tips_popup_round_trip(ctx, note)) return;
    IM_CHECK_NO_RET(h.app->search == "chair");
    IM_CHECK_NO_RET(std::strcmp(h.app->library_ui.search_buf, "chair") == 0);

    // A filter it can't read still says so under the box.
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "stars:9");
    IM_CHECK(wait_until(ctx, [&] { return !h.app->library.query().errors.empty(); }, 5));
    IM_CHECK_NO_RET(on_screen(h, h.app->library.query().errors[0]));
    IM_CHECK_NO_RET(on_screen(h, hydra::ui::detail::kSearchLineText));

    // With a song open the library is narrow; the line, the link and the
    // popup still show, and the Escape that closes the popup leaves the song
    // panel open.
    if (ctx->IsError()) return;
    ctx->ItemInputValue("**/##search", "chair");
    IM_CHECK(wait_until(ctx, [&] { return h.app->search == "chair" && h.app->library_shown_count() > 0; }, 5));
    h.app->select(h.app->library_row_at(0).entry, hydra::ui::SelectionSource::Click);
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return !ctx->ItemExists("**/Folder"); }, 5));
    IM_CHECK_NO_RET(on_screen(h, hydra::ui::detail::kSearchLineText));
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(ctx->ItemExists("**/Search tips##searchtips"));
    if (ctx->IsError()) return;
    if (!search_tips_popup_round_trip(ctx, note)) return;
    IM_CHECK_NO_RET(h.app->details_open());
    IM_CHECK_NO_RET(h.app->search == "chair");
    h.app->close_details();
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(wait_until(ctx, [&] { return ctx->ItemExists("**/Folder"); }, 5));
}

// The settings column lines up on one grid in Clone Hero. The three groups
// are one table drawn once per group, so their columns are one set (fails if
// a group's table is laid out on its own: the column then holds two tables).
// Every checkbox, Path limit's too, starts on the checkbox column's edge;
// every number box and the Difficulty list start on the control column's edge
// and end on one edge; the scores/points list starts on the unit column's.
void test_settings_grid(ImGuiTestContext* ctx) {
    using hydra::app::AnalysisField;
    using hydra::app::GameMode;
    Harness& h = harness(ctx);
    reset_app_at_default_settings(ctx, h);
    if (ctx->IsError()) return;
    IM_CHECK_NO_RET(h.app->game_mode() == GameMode::CloneHero);
    open_settings_panel(ctx);
    if (ctx->IsError()) return;

    // T2-A1: one table, five columns, an instance per group the game shows.
    std::vector<hydra::ui::detail::SettingGroup> groups;
    for (const AnalysisField& field : hydra::app::kAnalysisFields) {
        if (!hydra::ui::detail::game_offers_setting(field.setting, GameMode::CloneHero)) continue;
        const hydra::ui::detail::SettingGroup group = hydra::ui::detail::setting_group(field.setting);
        if (std::find(groups.begin(), groups.end(), group) == groups.end()) groups.push_back(group);
    }
    const std::vector<ImGuiTable*> tables = settings_form_tables(ctx);
    IM_CHECK_EQ_NO_RET(tables.size(), size_t{1});
    if (ctx->IsError() || tables.empty()) return;
    const ImGuiTable* form = tables.front();
    IM_CHECK_EQ_NO_RET(form->ColumnsCount, kFormColumnCount);
    IM_CHECK_EQ_NO_RET(static_cast<size_t>(form->InstanceCurrent) + 1, groups.size());
    if (ctx->IsError()) return;

    // T2-A2: the six checkboxes, one in each group at least, on one edge.
    const float on_off_x = form->Columns[kFormOnOffColumn].WorkMinX;
    for (const char* box : {"##prodrums", "##bass2x", "##noteshuffle", "##legacyfills", "##mslimit",
                            "##safepaths"}) {
        ctx->LogInfo("checkbox %s", box);
        IM_CHECK_EQ_NO_RET(ctx->ItemInfo((std::string("**/") + box).c_str()).RectFull.Min.x, on_off_x);
    }
    if (ctx->IsError()) return;

    // T2-A3: the Difficulty list and the five number boxes start on one edge
    // and end on one edge, and the scores/points list starts on the unit
    // column's.
    const float control_x = form->Columns[kFormControlColumn].WorkMinX;
    const ImRect difficulty = ctx->ItemInfo(settings_control(ctx, "##prodrums", "##difficulty")).RectFull;
    IM_CHECK_EQ_NO_RET(difficulty.Min.x, control_x);
    for (const char* box : {"##spcap", "##earlyfillwindow", "##songspeed", "##depthvalue", "##mslimitvalue"}) {
        ctx->LogInfo("number box %s", box);
        IM_CHECK_EQ_NO_RET(ctx->ItemInfo((std::string("**/") + box).c_str()).RectFull.Min.x, control_x);
        // A number box's right edge is summed from its parts, so it can differ
        // from the list's by float rounding; a different width differs by px.
        IM_CHECK_LE_NO_RET(ImFabs(number_box_right(ctx, box) - difficulty.Max.x), 0.01f);
    }
    IM_CHECK_EQ_NO_RET(ctx->ItemInfo(settings_control(ctx, "##mslimit", "##depthmode")).RectFull.Min.x,
                       form->Columns[kFormUnitColumn].WorkMinX);
    if (ctx->IsError()) return;
    close_settings_panel(ctx);
}

// The app's spacing is Dear ImGui's default, scaled by the scale the app
// draws at (the user kept today's values), and a group heading has no side
// padding, so no short line is drawn before any heading's text.
void test_theme_spacing(ImGuiTestContext* ctx) {
    (void)ctx;
    const ImGuiStyle fresh = hydra::ui::scaled_style(ImGuiStyle(), hydra::ui::g_ui_scale);
    const ImGuiStyle& app = ImGui::GetStyle();
    // T2-A6
    IM_CHECK_EQ_NO_RET(app.WindowPadding.x, fresh.WindowPadding.x);
    IM_CHECK_EQ_NO_RET(app.WindowPadding.y, fresh.WindowPadding.y);
    IM_CHECK_EQ_NO_RET(app.ItemSpacing.x, fresh.ItemSpacing.x);
    IM_CHECK_EQ_NO_RET(app.ItemSpacing.y, fresh.ItemSpacing.y);
    IM_CHECK_EQ_NO_RET(app.CellPadding.x, fresh.CellPadding.x);
    IM_CHECK_EQ_NO_RET(app.CellPadding.y, fresh.CellPadding.y);
    IM_CHECK_EQ_NO_RET(app.FramePadding.x, fresh.FramePadding.x);
    IM_CHECK_EQ_NO_RET(app.FramePadding.y, fresh.FramePadding.y);
    // T2-A7
    IM_CHECK_EQ_NO_RET(app.SeparatorTextPadding.x, 0.0f);
    IM_CHECK_EQ_NO_RET(app.SeparatorTextPadding.y, fresh.SeparatorTextPadding.y);
}

// A greyed checkbox has a border in the theme's border colour, and the
// border ends with it: a live checkbox's frame border is never touched.
void test_greyed_checkbox_border(ImGuiTestContext* ctx) {
    (void)ctx;
    const float before = ImGui::GetStyle().FrameBorderSize;
    hydra::ui::begin_disabled_checkbox(true);
    const float greyed = ImGui::GetStyle().FrameBorderSize;
    const ImVec4 border = ImGui::GetStyleColorVec4(ImGuiCol_Border);
    hydra::ui::end_disabled_checkbox(true);
    const float after = ImGui::GetStyle().FrameBorderSize;
    IM_CHECK_GT_NO_RET(greyed, 0.0f);
    IM_CHECK_EQ_NO_RET(border.x, hydra::ui::kBorderColor.x);
    IM_CHECK_EQ_NO_RET(border.y, hydra::ui::kBorderColor.y);
    IM_CHECK_EQ_NO_RET(border.z, hydra::ui::kBorderColor.z);
    IM_CHECK_EQ_NO_RET(border.w, hydra::ui::kBorderColor.w);
    IM_CHECK_EQ_NO_RET(after, before);

    hydra::ui::begin_disabled_checkbox(false);
    const float live = ImGui::GetStyle().FrameBorderSize;
    hydra::ui::end_disabled_checkbox(false);
    IM_CHECK_EQ_NO_RET(live, before);
    IM_CHECK_EQ_NO_RET(ImGui::GetStyle().FrameBorderSize, before);
}

}  // namespace

const std::vector<TestEntry>& library_tests() {
    static const std::vector<TestEntry> entries = {
        {"scan", test_scan},
        {"difficulty", test_difficulty},
        {"note-shuffle-switch", test_note_shuffle_switch},
        {"settings-button", test_settings_button},
        {"engine-wildcard-patches", test_engine_wildcard_patches},
        {"settings-reset", test_settings_reset},
        {"settings-safe-paths", test_settings_safe_paths},
        {"settings-early-fill", test_settings_early_fill},
        {"settings-legacy-fills-text", test_settings_legacy_fills_text},
        {"settings-song-speed", test_settings_song_speed},
        {"rules-error", test_rules_error},
        {"settings-error", test_settings_error},
        {"library-state-per-app", test_library_state_per_app},
        {"view-settings", test_view_settings},
        {"library-search", test_library_search},
        {"analyze-follows-chip", test_analyze_follows_chip},
        {"library-cant-analyze", test_library_cant_analyze},
        {"library-sort-scroll", test_library_sort_scroll},
        {"library-column-order", test_library_column_order},
        {"library-layout", test_library_layout},
        {"settings-grid", test_settings_grid},
        {"theme-spacing", test_theme_spacing},
        {"greyed-checkbox-border", test_greyed_checkbox_border},
        {"library-column-widths", test_library_column_widths},
        {"library-widths-hold", test_library_widths_hold},
        {"library-click-keeps-row-in-place", test_library_click_keeps_row_in_place},
        {"library-next-scrolls-just-enough", test_library_next_scrolls_just_enough},
        {"library-columns-at-start", test_library_columns_at_start},
        {"library-twin-rows", test_library_twin_rows},
        {"startup-screen", test_startup_screen},
        {"startup-library-read-bar", test_startup_library_read_bar},
        {"old-library-set-aside", test_old_library_set_aside},
        {"rescan-on-open", test_rescan_on_open},
        {"rescan-on-open-cancel", test_rescan_on_open_cancel},
        {"job-answers", test_job_answers},
        {"scan-strip", test_scan_strip},
        {"scan-entries", test_scan_entries},
        {"scan-empty-library", test_scan_empty_library},
        {"scan-finished", test_scan_finished},
        {"scan-screens-printed", test_scan_screens_printed},
        {"scan-missing-folder", test_scan_missing_folder},
        {"version-bar", test_version_bar},
        {"library-search-tips", test_library_search_tips},
    };
    return entries;
}

}  // namespace uitest
