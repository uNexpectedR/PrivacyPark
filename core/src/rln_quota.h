#pragma once
// The RLN send budget of this node, for co-op pacing: {"rate", "remaining", "epoch", "epochSec"}
// (messages per epoch, left in this one, its index, its length in seconds). {} when RLN is off or
// unknown. Blocks on rln_module calls (up to seconds): call it only off any thread that must stay quick.
// Needs the Logos SDK (logos_lp_client.h): the module's build only, not the rules tests.
#include <nlohmann/json.hpp>
#include <string>

namespace privacy_park {
nlohmann::json rlnQuota(const std::string& module);
}
