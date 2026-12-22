#pragma once
// Privacy Park's module surface on gk::Host. The view draws and sends keys; this host
// turns that into the game's integer input and projects the picture to the view.
#include <functional>
#include <memory>
#include "host.h"

namespace privacy_park {
std::unique_ptr<gk::Host> makeHost(std::function<std::string()> dataDir = nullptr,
                                   std::function<std::unique_ptr<gk::ScoreTransport>()> transport = nullptr,
                                   std::function<std::unique_ptr<gk::Claimer>()> claimer = nullptr);
}
