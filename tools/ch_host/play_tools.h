// The play tools of ch_host.exe (play_tools.cpp). The tools themselves
// register through play_tools.cpp's ToolFile; this header gives other tool
// files the one fact they need about the play state.

#pragma once

namespace ch_host {

// Whether a play session (ch_play_chart or ch_run_chart) is running now.
bool play_running();

}  // namespace ch_host
