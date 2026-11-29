## every start of the installed exe checks, and a copy never does
location: code/tests/test_update_state.cpp:180
check: app->update_check_running() | true | left made at: code/src/ui/app_state.cpp:1159; code/src/ui/app_state.cpp:1153-1157 | right made at: code/tests/test_update_state.cpp:187 | same function: no
check: status.text | "Checking for updates..." | left made at: code/src/ui/app_state.cpp:1180-1182 | right made at: code/tests/test_update_state.cpp:189 | same function: no
check: status.dimmed.empty() | true | left made at: code/src/ui/app_state.cpp:1169 | right made at: code/tests/test_update_state.cpp:190 | same function: no
check: status.dot == Dot::Neutral | true | left made at: code/src/ui/app_state.cpp:1169 | right made at: code/tests/test_update_state.cpp:191 | same function: no
check: status.update_button | false | left made at: code/src/ui/app_state.cpp:1169 | right made at: code/tests/test_update_state.cpp:192 | same function: no
check: app->update_check_running() | false | left made at: code/src/ui/app_state.cpp:1159 | right made at: code/tests/test_update_state.cpp:198 | same function: no
check: app->update.phase == Phase::None | true | left made at: code/src/ui/app_state.cpp:1142-1146 | right made at: code/tests/test_update_state.cpp:204 | same function: no
check: status.text.empty() | true | left made at: code/src/ui/app_state.cpp:1176-1179 | right made at: code/tests/test_update_state.cpp:206 | same function: no
check: status.dimmed | "Only the installed copy of Hydra Deluxe checks for updates." | left made at: code/src/ui/app_state.cpp:1177; code/src/ui/update_job.h:91 | right made at: code/tests/test_update_state.cpp:207 | same function: no
check: status.dot == Dot::Neutral | true | left made at: code/src/ui/app_state.cpp:1176-1179 | right made at: code/tests/test_update_state.cpp:208 | same function: no
check: status.update_button | false | left made at: code/src/ui/app_state.cpp:1176-1179 | right made at: code/tests/test_update_state.cpp:209 | same function: no
input: installed flag | source: a production function the test replaces | replaces: hydra::app::installed_by_setup | stands in: returns a value the test builds code/tests/test_update_state.cpp:86 | trace: code/tests/test_update_state.cpp:86 -> code/tests/test_update_state.cpp:196 -> code/src/app/config.h:39 -> code/src/app/config.cpp:71 -> code/src/ui/app_state.cpp:1154
input: latest release reply | source: a production function the test replaces | replaces: hydra::net fetcher | stands in: returns a value the test builds code/tests/test_update_state.cpp:96-104 | trace: code/tests/test_update_state.cpp:57 -> code/tests/update_reply.h:30-41 -> code/tests/update_reply.h:31 -> code/testdata/update/latest.json
input: signature text | source: a production function the test replaces | replaces: hydra::net fetcher | stands in: returns a file's content code/tests/test_update_state.cpp:102 | trace: code/tests/test_update_state.cpp:58 -> code/tests/update_reply.h:22 -> code/testdata/update/sample.bin.sig
input: update public key | source: a file under testdata | trace: code/tests/test_update_state.cpp:129 -> code/tests/update_fixtures.h:19-23 -> code/tests/update_reply.h:45-52 -> code/testdata/update/test-public-key.txt
input: settings last_run_version | source: a value the test builds in code | trace: code/tests/test_update_state.cpp:121-125 -> code/tests/test_update_state.cpp:52

## a newer release is offered; Later keeps an Update button and writes nothing
location: code/tests/test_update_state.cpp:214
check: app->update.text | "Hydra Deluxe 9.9.9 is available." | left made at: code/src/ui/app_state.cpp:1150; code/src/ui/app_state.cpp:1110-1112 | right made at: code/tests/test_update_state.cpp:217 | same function: no
check: hydra::core::version_text(app->update.release->version) | "9.9.9" | left made at: code/src/core/app_version.h:70-73; code/src/app/update_release.cpp:98 | right made at: code/tests/test_update_state.cpp:219 | same function: no
check: offered.text | "Hydra Deluxe 9.9.9 is available." | left made at: code/src/ui/app_state.cpp:1170-1174 | right made at: code/tests/test_update_state.cpp:222 | same function: no
check: offered.dot == Dot::Available | true | left made at: code/src/ui/app_state.cpp:1172 | right made at: code/tests/test_update_state.cpp:223 | same function: no
check: offered.update_button | false | left made at: code/src/ui/app_state.cpp:1169 | right made at: code/tests/test_update_state.cpp:224 | same function: no
check: Settings::load_file(w.paths.ini).skipped_update_version.empty() | true | left made at: code/src/app/config.cpp:204 | right made at: code/tests/test_update_state.cpp:229 | same function: no
check: app->update.phase == Phase::None | true | left made at: code/src/ui/app_state.cpp:1315-1319 | right made at: code/tests/test_update_state.cpp:232 | same function: no
check: app->update.text.empty() | true | left made at: code/src/ui/app_state.cpp:1318 | right made at: code/tests/test_update_state.cpp:233 | same function: no
check: ini_text() | before | left made at: code/tests/test_update_state.cpp:227 | right made at: code/tests/test_update_state.cpp:228 | same function: yes code/tests/test_update_state.cpp:227
check: status.text | "Hydra Deluxe 9.9.9 is available." | left made at: code/src/ui/app_state.cpp:1189-1191 | right made at: code/tests/test_update_state.cpp:236 | same function: no
check: status.dot == Dot::Available | true | left made at: code/src/ui/app_state.cpp:1190 | right made at: code/tests/test_update_state.cpp:237 | same function: no
check: status.dimmed.empty() | true | left made at: code/src/ui/app_state.cpp:1192-1193 | right made at: code/tests/test_update_state.cpp:238 | same function: no
check: status.update_button | true | left made at: code/src/ui/app_state.cpp:1194 | right made at: code/tests/test_update_state.cpp:239 | same function: no
check: notes.empty() | false | left made at: code/tests/test_update_state.cpp:241; code/src/app/update_release.cpp:98 | right made at: code/tests/test_update_state.cpp:242 | same function: no
check: app->update.found->notes | notes | left made at: code/src/ui/app_state.cpp:1243; code/src/ui/update_job.cpp:37 | right made at: code/tests/test_update_state.cpp:241 | same function: cannot tell
check: app->update.phase == Phase::Downloading | true | left made at: code/src/ui/app_state.cpp:1270 | right made at: code/tests/test_update_state.cpp:247 | same function: no
check: app->update.text | "Downloading Hydra Deluxe 9.9.9..." | left made at: code/src/ui/app_state.cpp:1270 | right made at: code/tests/test_update_state.cpp:248 | same function: no
check: w.canned.launched | hydra::join_folder(w.folder, "HydraDeluxe-9.9.9-setup.exe") | left made at: code/tests/test_update_state.cpp:111-116; code/src/ui/app_state.cpp:1296 | right made at: code/tests/test_update_state.cpp:251; code/src/core/winstr.h:86 | same function: no
input: latest release reply | source: a production function the test replaces | replaces: hydra::net fetcher | stands in: returns a value the test builds code/tests/test_update_state.cpp:96-104 | trace: code/tests/test_update_state.cpp:57 -> code/tests/update_reply.h:30-41 -> code/tests/update_reply.h:31 -> code/testdata/update/latest.json
input: download of installer | source: a production function the test replaces | replaces: hydra::net downloader | stands in: returns a file's content code/tests/test_update_state.cpp:64-69 | trace: code/tests/test_update_state.cpp:105-110 -> code/tests/test_update_state.cpp:66 -> code/tests/update_reply.h:25 -> code/testdata/update/sample.bin
input: installer launch | source: a production function the test replaces | replaces: hydra::ui launch_installer | stands in: records its arguments code/tests/test_update_state.cpp:111-116 | trace: code/tests/test_update_state.cpp:111-116 -> code/tests/test_update_state.cpp:74-76
input: download folder | source: a production function the test replaces | replaces: hydra::ui update_folder | stands in: returns a value the test builds code/tests/test_update_state.cpp:94-95 | trace: code/tests/test_update_state.cpp:94-95 -> code/src/ui/update_job.h:153
input: settings ini file | source: a file the test writes itself | trace: code/tests/test_update_state.cpp:83 -> code/tests/test_update_state.cpp:227-229

## Skip this version names the release as skipped; a newer one is offered
location: code/tests/test_update_state.cpp:254
check: app->update.phase == Phase::None | true | left made at: code/src/ui/app_state.cpp:1306-1319 | right made at: code/tests/test_update_state.cpp:259 | same function: no
check: Settings::load_file(w.paths.ini).skipped_update_version | "9.9.9" | left made at: code/src/app/config.cpp:204; code/src/ui/app_state.cpp:1309-1311 | right made at: code/tests/test_update_state.cpp:260 | same function: no
check: status.text | "Hydra Deluxe 9.9.9 is available." | left made at: code/src/ui/app_state.cpp:1189-1191 | right made at: code/tests/test_update_state.cpp:262 | same function: no
check: status.dimmed | "Skipped." | left made at: code/src/ui/app_state.cpp:1193; code/src/ui/update_job.h:96 | right made at: code/tests/test_update_state.cpp:263 | same function: no
check: status.dot == Dot::Available | true | left made at: code/src/ui/app_state.cpp:1190 | right made at: code/tests/test_update_state.cpp:264 | same function: no
check: status.update_button | false | left made at: code/src/ui/app_state.cpp:1194 | right made at: code/tests/test_update_state.cpp:265 | same function: no
check: app->update.phase == Phase::None | true | left made at: code/src/ui/app_state.cpp:1249-1254 | right made at: code/tests/test_update_state.cpp:267 | same function: no
check: app->update.phase == Phase::None | true | left made at: code/src/ui/app_state.cpp:1246 | right made at: code/tests/test_update_state.cpp:273 | same function: no
check: app->update.text.empty() | true | left made at: code/src/ui/app_state.cpp:1142-1146 | right made at: code/tests/test_update_state.cpp:274 | same function: no
check: status.text | "Hydra Deluxe 9.9.9 is available." | left made at: code/src/ui/app_state.cpp:1191 | right made at: code/tests/test_update_state.cpp:276 | same function: no
check: status.dimmed | "Skipped." | left made at: code/src/ui/app_state.cpp:1193 | right made at: code/tests/test_update_state.cpp:277 | same function: no
check: app->update.phase == Phase::Offered | true | left made at: code/src/ui/app_state.cpp:1246; code/src/ui/app_state.cpp:1148-1151 | right made at: code/tests/test_update_state.cpp:285 | same function: no
check: app->update.text | "Hydra Deluxe 9.9.10 is available." | left made at: code/src/ui/app_state.cpp:1150; code/src/ui/app_state.cpp:1110-1112 | right made at: code/tests/test_update_state.cpp:286 | same function: no
input: latest release reply 9.9.9 | source: a production function the test replaces | replaces: hydra::net fetcher | stands in: returns a value the test builds code/tests/test_update_state.cpp:96-104 | trace: code/tests/test_update_state.cpp:57 -> code/tests/update_reply.h:30-41 -> code/testdata/update/latest.json
input: latest release reply 9.9.10 | source: a production function the test replaces | replaces: hydra::net fetcher | stands in: returns a value the test builds code/tests/test_update_state.cpp:96-104 | trace: code/tests/test_update_state.cpp:282 -> code/tests/update_reply.h:30-41 -> code/testdata/update/latest.json
input: settings loaded from ini | source: a file the test writes itself | trace: code/tests/test_update_state.cpp:271 -> code/src/ui/app_state.cpp:1309-1311 -> code/tests/test_update_state.cpp:260

## the same or an older release lands in the resting Up to date
location: code/tests/test_update_state.cpp:289
check: app->update.phase == Phase::None | true | left made at: code/src/ui/app_state.cpp:1237-1240 | right made at: code/tests/test_update_state.cpp:296 | same function: no
check: app->update.text.empty() | true | left made at: code/src/ui/app_state.cpp:1142-1146 | right made at: code/tests/test_update_state.cpp:297 | same function: no
check: app->update.release.has_value() | false | left made at: code/src/ui/app_state.cpp:1148-1151 | right made at: code/tests/test_update_state.cpp:298 | same function: no
check: app->update.found.has_value() | false | left made at: code/src/ui/app_state.cpp:1239 | right made at: code/tests/test_update_state.cpp:299 | same function: no
check: status.text | "Up to date" | left made at: code/src/ui/app_state.cpp:1198; code/src/ui/update_job.h:95 | right made at: code/tests/test_update_state.cpp:301 | same function: no
check: status.dimmed.empty() | true | left made at: code/src/ui/app_state.cpp:1169 | right made at: code/tests/test_update_state.cpp:302 | same function: no
check: status.dot == Dot::UpToDate | true | left made at: code/src/ui/app_state.cpp:1197 | right made at: code/tests/test_update_state.cpp:303 | same function: no
check: status.update_button | false | left made at: code/src/ui/app_state.cpp:1169 | right made at: code/tests/test_update_state.cpp:304 | same function: no
input: release tag running version | source: a value the test builds in code | trace: code/tests/test_update_state.cpp:291 -> code/tests/test_update_state.cpp:52 -> code/src/core/app_version.h:85-89
input: release tag v0.0.1 | source: a value the test builds in code | trace: code/tests/test_update_state.cpp:291
input: latest release reply | source: a production function the test replaces | replaces: hydra::net fetcher | stands in: returns a value the test builds code/tests/test_update_state.cpp:96-104 | trace: code/tests/test_update_state.cpp:293 -> code/tests/update_reply.h:30-41 -> code/testdata/update/latest.json

## a failed start-up check shows in the resting status with its plain_error
location: code/tests/test_update_state.cpp:310
check: held.text | "Checking for updates..." | left made at: code/src/ui/app_state.cpp:1180-1182 | right made at: code/tests/test_update_state.cpp:336 | same function: no
check: held.dot == Dot::Neutral | true | left made at: code/src/ui/app_state.cpp:1169 | right made at: code/tests/test_update_state.cpp:337 | same function: no
check: app->update.phase == Phase::None | true | left made at: code/src/ui/app_state.cpp:1227-1233 | right made at: code/tests/test_update_state.cpp:341 | same function: no
check: app->update.text.empty() | true | left made at: code/src/ui/app_state.cpp:1142-1146 | right made at: code/tests/test_update_state.cpp:342 | same function: no
check: app->update.detail.empty() | true | left made at: code/src/ui/app_state.cpp:1145 | right made at: code/tests/test_update_state.cpp:343 | same function: no
check: status.text | "Hydra couldn't check for updates when it started." | left made at: code/src/ui/app_state.cpp:1185; code/src/ui/update_job.h:94 | right made at: code/tests/test_update_state.cpp:345 | same function: no
check: status.dimmed | sentence | left made at: code/src/ui/app_state.cpp:1186; code/src/ui/app_state.cpp:1231; code/src/app/user_messages.cpp:219 | right made at: code/tests/test_update_state.cpp:316; code/tests/test_update_state.cpp:319 | same function: no
check: status.dot == Dot::Neutral | true | left made at: code/src/ui/app_state.cpp:1169 | right made at: code/tests/test_update_state.cpp:347 | same function: no
check: status.update_button | false | left made at: code/src/ui/app_state.cpp:1169 | right made at: code/tests/test_update_state.cpp:348 | same function: no
input: failure thrown by fetch | source: an error or reply the test produces itself | trace: code/tests/test_update_state.cpp:313-320 -> code/tests/test_update_state.cpp:326-329 -> code/tests/test_update_state.cpp:99
input: expected sentence | source: a value the test builds in code | trace: code/tests/test_update_state.cpp:316; code/tests/test_update_state.cpp:319
input: latest release URL fetch | source: a production function the test replaces | replaces: hydra::net fetcher | stands in: throws code/tests/test_update_state.cpp:326-329 | trace: code/tests/test_update_state.cpp:96-99 -> code/src/ui/update_job.h:23

## the Updated note's OK offers a found release, or gives way to the resting status
location: code/tests/test_update_state.cpp:354
check: app->update.phase == Phase::Updated | true | left made at: code/src/ui/app_state.cpp:1123-1126 | right made at: code/tests/test_update_state.cpp:361 | same function: no
check: app->version_bar_status().dot == Dot::Neutral | true | left made at: code/src/ui/app_state.cpp:1172 | right made at: code/tests/test_update_state.cpp:362 | same function: no
check: app->update.phase == Phase::Offered | true | left made at: code/src/ui/app_state.cpp:1325-1332; code/src/ui/app_state.cpp:1148-1151 | right made at: code/tests/test_update_state.cpp:364 | same function: no
check: app->update.text | "Hydra Deluxe 9.9.9 is available." | left made at: code/src/ui/app_state.cpp:1150 | right made at: code/tests/test_update_state.cpp:365 | same function: no
check: app->update.phase == Phase::Updated | true | left made at: code/src/ui/app_state.cpp:1123-1126 | right made at: code/tests/test_update_state.cpp:371 | same function: no
check: app->update.phase == Phase::None | true | left made at: code/src/ui/app_state.cpp:1325-1332 | right made at: code/tests/test_update_state.cpp:373 | same function: no
check: status.text | "Hydra Deluxe 9.9.9 is available." | left made at: code/src/ui/app_state.cpp:1191 | right made at: code/tests/test_update_state.cpp:375 | same function: no
check: status.dimmed | "Skipped." | left made at: code/src/ui/app_state.cpp:1193 | right made at: code/tests/test_update_state.cpp:376 | same function: no
check: status.dot == Dot::Available | true | left made at: code/src/ui/app_state.cpp:1190 | right made at: code/tests/test_update_state.cpp:377 | same function: no
check: app->update.phase == Phase::Updated | true | left made at: code/src/ui/app_state.cpp:1123-1126 | right made at: code/tests/test_update_state.cpp:384 | same function: no
check: app->update.phase == Phase::None | true | left made at: code/src/ui/app_state.cpp:1325-1328 | right made at: code/tests/test_update_state.cpp:386 | same function: no
check: app->version_bar_status().text | "Up to date" | left made at: code/src/ui/app_state.cpp:1198 | right made at: code/tests/test_update_state.cpp:387 | same function: no
check: app->version_bar_status().dot == Dot::UpToDate | true | left made at: code/src/ui/app_state.cpp:1197 | right made at: code/tests/test_update_state.cpp:388 | same function: no
input: last_run_version | source: a value the test builds in code | trace: code/tests/test_update_state.cpp:357 -> code/src/ui/app_state.cpp:1123-1124
input: skipped_update_version | source: a value the test builds in code | trace: code/tests/test_update_state.cpp:368 -> code/src/ui/app_state.cpp:1163
input: latest release reply | source: a production function the test replaces | replaces: hydra::net fetcher | stands in: returns a value the test builds code/tests/test_update_state.cpp:96-104 | trace: code/tests/test_update_state.cpp:57 -> code/tests/update_reply.h:30-41 -> code/testdata/update/latest.json

## named_version is the app's name and the version
location: code/tests/test_update_state.cpp:394
check: hydra::core::named_version(hydra::core::AppVersion{2, 11, 1}) | "Hydra Deluxe 2.11.1" | left made at: code/src/core/app_version.h:78-80 | right made at: code/tests/test_update_state.cpp:395 | same function: no
input: version 2.11.1 | source: a value the test builds in code | trace: code/tests/test_update_state.cpp:395

## test_panel_close_cancels
location: code/tests/ui/uitest_details.cpp:1079
check: !h.app->details_open() | true | left made at: code/src/ui/app_state.h:385 | right made at: code/tests/ui/uitest_details.cpp:1090 | same function: no
check: wait_until(ctx, [&] { return h.app->view_settled(); }, 30) | true | left made at: code/src/ui/app_state.h:498; code/tests/ui/uitest_engine.cpp:265 | right made at: code/tests/ui/uitest_details.cpp:1091 | same function: no
check: h.app->viewed.state == hydra::ui::ViewedSong::State::None | true | left made at: code/src/ui/app_state.cpp:369-370; code/src/ui/app_state.cpp:384 | right made at: code/tests/ui/uitest_details.cpp:1092 | same function: no
check: h.app->view_row_status(0) == hydra::store::RecordStatus::NotAnalyzed | true | left made at: code/src/ui/app_state.cpp:307 | right made at: code/tests/ui/uitest_details.cpp:1093 | same function: no
check: h.app->store->record_count() == 0 | true | left made at: code/src/store/record_store.cpp:1595 | right made at: code/tests/ui/uitest_details.cpp:1094 | same function: no
check: wait_until(ctx, [&] { return gate.started() >= 1; }, 30) | true | left made at: code/tests/ui/uitest_harness.cpp:352-364; code/tests/ui/uitest_harness.cpp:375 | right made at: code/tests/ui/uitest_details.cpp:1087 | same function: no
input: song library scan | source: cannot tell | trace: code/tests/ui/uitest_details.cpp:1082 -> code/tests/ui/uitest_harness.cpp:496-510
input: view analysis | source: a production function the test replaces | replaces: hydra::ui view analyzer | stands in: waits then calls the real function code/tests/ui/uitest_harness.cpp:352-364 | trace: code/tests/ui/uitest_details.cpp:1084 -> code/tests/ui/uitest_harness.cpp:352-364
