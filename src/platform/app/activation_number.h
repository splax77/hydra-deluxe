// The number an activation shows. It lives in hydra_platform so a tool that
// links nothing else (ch_host) numbers the game's activations through the same
// owner as the Paths tab.

#ifndef HYDRA_APP_ACTIVATION_NUMBER_H
#define HYDRA_APP_ACTIVATION_NUMBER_H

#include <cstddef>

namespace hydra::app {

// The number an activation shows on screen, from its `position` (from 0) in a
// path's activations. Every screen, tool line and test that names an
// activation by number asks this, so the screen and the files never count
// apart (files keep the position).
int activation_number(std::size_t position);

}  // namespace hydra::app

#endif  // HYDRA_APP_ACTIVATION_NUMBER_H
