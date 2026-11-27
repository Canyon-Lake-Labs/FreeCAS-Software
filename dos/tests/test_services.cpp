// Built-in services: the dependency graph is valid, autostart brings them up, dependents stop
// first, the indexer finds files, and the unimplemented audio service fails with its reason.
#include <fstream>

#include "core.hpp"
#include "t.hpp"

using namespace dos;

std::string test_root();

TEST(services_builtin_graph_and_autostart) {
    test_root();
    auto& S = ServiceManager::get();
    std::string err;
    auto order = S.order(&err);
    CHECK(err.empty());
    auto pos = [&](const std::string& id) { return std::find(order.begin(), order.end(), id) - order.begin(); };
    CHECK(pos("EVENTLOG") < pos("REGSVC"));
    CHECK(pos("REGSVC") < pos("NETSVC"));
    CHECK(pos("FSMON") < pos("SEARCHIDX"));
    std::vector<std::string> report;
    S.start_auto(&report);
    for (const char* id : {"EVENTLOG", "REGSVC", "FSMON", "TIMESVC", "SEARCHIDX"})
        CHECK(S.info(id)->state == SvcState::Running);
    CHECK(S.info("AUDIOSVC")->state == SvcState::Stopped);  // not autostart
    CHECK(!report.empty());
}

TEST(services_stop_dependents_first) {
    test_root();
    auto& S = ServiceManager::get();
    CHECK(S.start("SEARCHIDX"));
    CHECK(S.stop("FSMON"));
    CHECK(S.info("SEARCHIDX")->state == SvcState::Stopped);
    CHECK(S.start("SEARCHIDX"));  // starts FSMON again first
    CHECK(S.info("FSMON")->state == SvcState::Running);
}

TEST(services_search_index_finds_files) {
    std::string root = test_root();
    { std::ofstream(root + "/drive/DOCS/zebra_notes.txt") << "hi"; }
    auto& S = ServiceManager::get();
    CHECK(S.restart("SEARCHIDX"));
    auto hits = search_files("ZEBRA");
    CHECK_EQ(hits.size(), size_t(1));
    CHECK(!hits.empty() && hits[0].find("zebra_notes.txt") != std::string::npos);
    CHECK(search_files("").empty());
    CHECK(search_index_size() >= 1);
}

TEST(services_audio_reports_why) {
    test_root();
    std::string err;
    CHECK(!ServiceManager::get().start("AUDIOSVC", &err));
    CHECK(err.find("not implemented") != std::string::npos || err.find("no audio output driver") != std::string::npos);
    CHECK(ServiceManager::get().info("AUDIOSVC")->state == SvcState::Failed);
}
