#pragma once
#include "sim.hpp"
#include <nlohmann/json.hpp>

namespace privacy_park {

int packFromView(const nlohmann::json& in, int& lastAim);
int64_t jsonNum(const nlohmann::json& j, const char* k, int64_t fallback);
// cam: the player this view belongs to ("me"); focus: who the camera follows (default cam).
void fillPicture(const Sim& s, const Node& cam, int64_t ww, int64_t hh, nlohmann::json& out, const Node* focus = nullptr);

}
