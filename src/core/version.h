// The app name and taskbar identity, single-sourced from CMakeLists.txt via
// target_compile_definitions. The window and the taskbar use them. The
// installer reads the same strings from CMakeLists.txt, so a rename is one
// edit there. The release version is not here: running_version() in
// src/core/app_version.h owns it. Stored results are stamped separately
// (src/store/stored_versions.h).

#ifndef HYDRA_CORE_VERSION_H
#define HYDRA_CORE_VERSION_H

#ifndef HYDRA_APP_NAME
#error "HYDRA_APP_NAME must be defined by the build (see CMakeLists.txt)"
#endif
#ifndef HYDRA_APP_USER_MODEL_ID
#error "HYDRA_APP_USER_MODEL_ID must be defined by the build (see CMakeLists.txt)"
#endif

// A narrow string literal macro as a wide literal ("x" becomes L"x").
#define HYDRA_WIDEN_(s) L##s
#define HYDRA_WIDEN(s) HYDRA_WIDEN_(s)

namespace hydra {
// Window title and the taskbar identity (AppUserModelID). The title is the
// bare name, with no version. The AppUserModelID keeps its old value so
// existing taskbar pins still group with the running window; the installer's
// Start Menu shortcut carries the same one.
inline constexpr const wchar_t* kWindowTitleW = HYDRA_WIDEN(HYDRA_APP_NAME);
inline constexpr const wchar_t* kAppUserModelIDW = HYDRA_WIDEN(HYDRA_APP_USER_MODEL_ID);
}  // namespace hydra

#endif  // HYDRA_CORE_VERSION_H
