#include "rln_quota.h"
#include "rln_claim.h"
#include "logos_lp_client.h"
#include <atomic>
#include <chrono>

using nlohmann::json;

namespace privacy_park {

namespace {

json parse(const json& r) {
    if (r.is_string()) {
        json v = json::parse(r.get<std::string>(), nullptr, false);
        if (!v.is_discarded()) return v;
    }
    return r;
}

int64_t num(const json& x, const char* k) {
    return x.is_object() && x.contains(k) && x[k].is_number_integer() ? x[k].get<int64_t>() : -1;
}

std::atomic<int64_t> epochSecCache{0};   // the registry's epoch length never changes: asked once

}  // namespace

json rlnQuota(const std::string& module) {
    logos::LpClient rln("rln_module", module);
    logos::CallError err;
    auto ask = [&](const char* method, const json& args) {
        json r = parse(rln.invoke(method, args, &err, 8000));
        if (r.is_object() && r.contains("value")) r = parse(r["value"]);
        return r;
    };
    int64_t epochSec = epochSecCache.load();
    if (epochSec <= 0) {
        epochSec = num(ask("get_registry_parameters", json::array({gk::kLogosTestRegistry, gk::kLogosRlnIdentifier})), "epoch_size_sec");
        if (epochSec > 0) epochSecCache = epochSec;
    }
    const std::string now = std::to_string(std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count());
    const json q = ask("get_epoch_quota", json::array({gk::kLogosTestRegistry, gk::kLogosRlnIdentifier, now}));
    const int64_t rate = num(q, "rate_limit"), left = num(q, "remaining"), epoch = num(q, "epoch_index");
    if (rate <= 0 || left < 0) return json::object();
    return json{{"rate", rate}, {"remaining", left}, {"epoch", epoch}, {"epochSec", epochSec}};
}

}  // namespace privacy_park
