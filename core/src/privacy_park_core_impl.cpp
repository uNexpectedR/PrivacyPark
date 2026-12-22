#include "privacy_park_core_impl.h"
#include "privacy_park_host.h"
#include "delivery_scores.h"
#include "rln_claim.h"
#include "duo.hpp"
#include "rln_quota.h"
#include <mutex>
#include <nlohmann/json.hpp>

using nlohmann::json;

struct PrivacyParkCorePrivate {
    std::unique_ptr<gk::Host> host;
    privacy_park::DuoRoom duo;
    std::mutex duoMu;
    PrivacyParkCorePrivate()
        : duo([] { return gk::deliveryTransport("privacy_park_core"); }, [] { return privacy_park::rlnQuota("privacy_park_core"); }) {}
};

PrivacyParkCoreImpl::PrivacyParkCoreImpl() : d(new PrivacyParkCorePrivate) {
    d->host = privacy_park::makeHost([this] { return instancePersistencePath(); },
                                   [] { return gk::deliveryTransport("privacy_park_core"); },
                                   [] { return std::make_unique<gk::RlnClaim>("privacy_park_core", gk::ClaimTarget::fromEnv("PRIVACY_PARK")); });
}
PrivacyParkCoreImpl::~PrivacyParkCoreImpl() { delete d; }

std::string PrivacyParkCoreImpl::snapshot() { return d->host->snapshot(); }
std::string PrivacyParkCoreImpl::newGame(const std::string& optionsJson) { return d->host->newGame(optionsJson); }
std::string PrivacyParkCoreImpl::frame(const std::string& gameId, const std::string& inputJson) { return d->host->frame(gameId, inputJson); }
std::string PrivacyParkCoreImpl::abandon(const std::string& gameId) { return d->host->abandon(gameId); }
std::string PrivacyParkCoreImpl::record(const std::string& gameId) { return d->host->record(gameId); }
std::string PrivacyParkCoreImpl::checkRecord(const std::string& seedHex, const std::string& recordJson) { return d->host->checkRecord(seedHex, recordJson); }
std::string PrivacyParkCoreImpl::produce_auth(const std::string& requestJson) { return d->host->produceAuth(requestJson); }
std::string PrivacyParkCoreImpl::verify_auth(const std::string& requestJson) { return d->host->verifyAuth(requestJson); }
std::string PrivacyParkCoreImpl::postScore(const std::string& gameId) { return d->host->postScore(gameId); }
std::string PrivacyParkCoreImpl::leaderboard() { return d->host->leaderboard(10); }
std::string PrivacyParkCoreImpl::nickname() { return d->host->nickname(); }
std::string PrivacyParkCoreImpl::setNickname(const std::string& name) { return d->host->setNickname(name); }
std::string PrivacyParkCoreImpl::claim(const std::string& gameId) { return d->host->claim(gameId); }
std::string PrivacyParkCoreImpl::claimStatus(const std::string& gameId) { return d->host->claimStatus(gameId); }

std::string PrivacyParkCoreImpl::duoHost(const std::string& bindJson) {
    json j = json::object();
    if (!bindJson.empty()) {
        try { j = json::parse(bindJson); } catch (...) { return json{{"ok", false}, {"error", "bad json"}}.dump(); }
    }
    std::lock_guard<std::mutex> lock(d->duoMu);
    return d->duo.host(j).dump();
}

std::string PrivacyParkCoreImpl::duoJoin(const std::string& addrJson) {
    json j = json::object();
    if (!addrJson.empty()) {
        try { j = json::parse(addrJson); } catch (...) { return json{{"ok", false}, {"error", "bad json"}}.dump(); }
    }
    std::lock_guard<std::mutex> lock(d->duoMu);
    return d->duo.join(j).dump();
}

std::string PrivacyParkCoreImpl::duoFrame(const std::string& inputJson) {
    json j = json::object();
    if (!inputJson.empty()) {
        try { j = json::parse(inputJson); } catch (...) { return json{{"ok", false}, {"error", "bad json"}}.dump(); }
    }
    std::lock_guard<std::mutex> lock(d->duoMu);
    return d->duo.frame(j).dump();
}

std::string PrivacyParkCoreImpl::duoStop() {
    std::lock_guard<std::mutex> lock(d->duoMu);
    d->duo.stop();
    return json{{"ok", true}}.dump();
}
