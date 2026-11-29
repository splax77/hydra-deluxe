#include "app/activation_number.h"

namespace hydra::app {

int activation_number(std::size_t position) { return static_cast<int>(position) + 1; }

}  // namespace hydra::app
