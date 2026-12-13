// Writes a made-up Stage Tour install folder for tests of the install search
// (stagetour::find_user_install with a chosen folder): every file
// stagetour::install_files names, plus GameAssembly.dll. The files hold
// placeholder text, because the search only asks whether they are there.
// Tests that open songs write a real one with stinstall::write_install
// (stagetour_install.h).

#ifndef HYDRA_TESTS_STAGETOUR_INSTALL_FOLDER_H
#define HYDRA_TESTS_STAGETOUR_INSTALL_FOLDER_H

#include <filesystem>
#include <initializer_list>
#include <string>

#include "audio_chart_fixtures.h"  // write_text_file
#include "core/winstr.h"           // join_folder, os_path
#include "stagetour/song_file.h"   // install_files

namespace stfolder {

// GameAssembly.dll in `folder`, holding `text`: a different text length is a
// different size, which the search's build id fingerprint reads.
inline void write_game_assembly(const std::string& folder, const std::string& text) {
    audiochart::write_text_file(hydra::join_folder(folder, "GameAssembly.dll"), text);
}

// The install folder at `folder`, its folders made as needed.
inline void write_placeholder_install(const std::string& folder) {
    const hydra::stagetour::InstallFiles files = hydra::stagetour::install_files(folder);
    std::filesystem::create_directories(hydra::os_path(files.data_folder));
    for (const std::string& file : {files.package, files.decryptor_dll, files.fmod_dll}) {
        std::filesystem::create_directories(hydra::os_path(file).parent_path());
        audiochart::write_text_file(file, "placeholder");
    }
    write_game_assembly(folder, "first build");
}

}  // namespace stfolder

#endif
