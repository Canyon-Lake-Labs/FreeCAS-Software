// FreeCAS++ core tests. Each run uses a fresh temporary drive set.
#include <cstdlib>
#include <filesystem>
#include <unistd.h>

#include "core.hpp"
#include "sys.hpp"
#include "t.hpp"

using namespace dos;
namespace fs = std::filesystem;

// Shared fixture: point FREECAS_ROOT at a temp tree before anything touches the core.
std::string test_root() {
    static std::string root;
    if (root.empty()) {
        char tmpl[] = "/tmp/dos-test-XXXXXX";
        std::string base = mkdtemp(tmpl);
        fs::create_directories(base + "/drive");
        fs::create_directories(base + "/drive_d");
        fs::create_directories(base + "/drive_e");
        setenv("FREECAS_ROOT", (base + "/drive").c_str(), 1);
        unsetenv("FREECAS_ROOT_D");
        unsetenv("FREECAS_ROOT_E");
        boot_core();
        root = base;
    }
    return root;
}

TEST(json_roundtrip) {
    Json j = Json::parse(R"({"a": [1, 2.5, "x\u00e9", true, null], "b": {"c": "d"}})");
    CHECK_EQ(j["a"].size(), size_t(5));
    CHECK_EQ(j["a"].arr()[2].as_str(), std::string("x\xc3\xa9"));
    CHECK_EQ(j["b"]["c"].as_str(), std::string("d"));
    Json k = Json::parse(j.dump(1));
    CHECK(j == k);
    CHECK_EQ(Json::parse("[1,2]").dump(), std::string("[1, 2]"));
    bool threw = false;
    try { Json::parse("{bad"); } catch (...) { threw = true; }
    CHECK(threw);
}

TEST(json_python_format) {
    Json j = Json::object();
    j["b"] = 1;
    j["a"] = "x";
    // Python json.dumps(indent=1) sorts nothing by default, but our object is ordered; key/sep format matches.
    CHECK_EQ(j.dump(1), std::string("{\n \"a\": \"x\",\n \"b\": 1\n}"));
}

TEST(drive_resolve_confined) {
    std::string r = test_root();
    fs::create_directories(r + "/drive/Proj/Sub");
    auto p = Drives::get().resolve("C:\\PROJ\\sub");
    CHECK(p.has_value());
    CHECK_EQ(*p, fs::canonical(r + "/drive/Proj/Sub").string());
    auto esc = Drives::get().resolve("C:\\..\\..\\etc\\passwd");
    CHECK(!esc || Drives::get().inside(*esc));
    CHECK(!Drives::get().resolve("Q:\\x"));
    CHECK_EQ(Drives::get().to_dos(*p), std::string("C:\\Proj\\Sub"));
}

TEST(registry_set_get_undo_persist) {
    test_root();
    auto& R = Registry::get();
    R.set("Test\\Value", 42);
    CHECK_EQ(R.num("Test\\Value"), 42.0);
    R.set("Test\\Value", "hello");
    CHECK_EQ(R.str("Test\\Value"), std::string("hello"));
    CHECK(R.undo());
    CHECK_EQ(R.num("Test\\Value"), 42.0);
    R.load();
    CHECK_EQ(R.num("Test\\Value"), 42.0);
    CHECK_EQ(R.str("System\\Name"), std::string("FreeCAS"));
    int hits = 0;
    int w = R.watch("Test\\", [&](const std::string&) { hits++; });
    R.set("Test\\Other", true);
    R.unwatch(w);
    R.set("Test\\Other", false);
    CHECK_EQ(hits, 1);
    CHECK(R.erase("Test\\Other"));
    CHECK(R.value("Test\\Other").is_null());
}

TEST(event_bus) {
    int n = 0;
    std::string last;
    int id = EventBus::get().on("x.y", [&](const Event& e) { n++; last = e.data["k"].as_str(); });
    int all = EventBus::get().on("*", [&](const Event&) { n += 10; });
    EventBus::get().emit("x.y", Json(Json::Object{{"k", "v"}}));
    EventBus::get().off(id);
    EventBus::get().off(all);
    EventBus::get().emit("x.y");
    CHECK_EQ(n, 11);
    CHECK_EQ(last, std::string("v"));
}

TEST(services_dependencies) {
    test_root();
    auto& S = ServiceManager::get();
    std::vector<std::string> seq;
    S.add({"T_BASE", "Base", "", {}, false, [&](std::string&) { seq.push_back("base"); return true; }, [&] { seq.push_back("-base"); }, nullptr});
    S.add({"T_TOP", "Top", "", {"T_BASE"}, false, [&](std::string&) { seq.push_back("top"); return true; }, [&] { seq.push_back("-top"); }, nullptr});
    S.add({"T_BAD", "Bad", "", {}, false, [](std::string& e) { e = "nope"; return false; }, nullptr, nullptr});
    CHECK(S.start("T_TOP"));
    CHECK_EQ(seq.size(), size_t(2));
    CHECK_EQ(seq[0], std::string("base"));
    CHECK(S.stop("T_BASE"));
    CHECK_EQ(seq[2], std::string("-top"));
    std::string err;
    CHECK(!S.start("T_BAD", &err));
    CHECK(S.info("T_BAD")->state == SvcState::Failed);
    CHECK(err.find("nope") != std::string::npos);
    CHECK(S.order().size() >= 3);
}

TEST(processes_and_permissions) {
    test_root();
    auto& P = Processes::get();
    bool killed = false;
    int pid = P.start("Notepad", "app", "", [&] { killed = true; });
    CHECK(P.find(pid) != nullptr);
    CHECK_EQ(P.kill(std::to_string(pid)), 1);
    CHECK(killed);
    CHECK(P.find(pid) == nullptr);
    std::string err;
    CHECK_EQ(P.kill("KERNEL", &err), 0);
    Users::get().current = "USER";
    CHECK(!Users::get().can_write("C:\\FREECAS\\CONFIG\\X"));
    CHECK(Users::get().can_write("C:\\USERS\\USER\\a.txt"));
    Users::get().current = "ADMINISTRATOR";
    CHECK(Users::get().can_write("C:\\FREECAS\\CONFIG\\X"));
}

TEST(crypto_primitives) {
    CHECK_EQ(to_hex(digest("sha256", "abc")), std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    CHECK_EQ(to_hex(digest("md5", "")), std::string("d41d8cd98f00b204e9800998ecf8427e"));
    CHECK_EQ(crc32_of("123456789"), 0xCBF43926u);
    CHECK_EQ(base64("hello!?"), std::string("aGVsbG8hPw=="));
    CHECK_EQ(unbase64("aGVsbG8hPw=="), std::string("hello!?"));
    std::string key = random_bytes(32), plain;
    std::string box = aes_gcm_seal(key, "secret text", "aad");
    CHECK(aes_gcm_open(key, box, plain, "aad"));
    CHECK_EQ(plain, std::string("secret text"));
    box[14] ^= 1;
    CHECK(!aes_gcm_open(key, box, plain, "aad"));
    std::string h = password_hash("pw1");
    CHECK(password_verify("pw1", h));
    CHECK(!password_verify("pw2", h));
}

TEST(users_add_login) {
    test_root();
    auto& U = Users::get();
    U.current = "ADMINISTRATOR";
    std::string err;
    CHECK(U.add("ALICE", "standard", &err));
    CHECK(U.exists("ALICE"));
    CHECK(U.set_password("ALICE", "hunter2"));
    CHECK(!U.login("ALICE", "wrong", &err));
    CHECK(U.login("ALICE", "hunter2", &err));
    CHECK_EQ(U.current, std::string("ALICE"));
    U.current = "ADMINISTRATOR";
    CHECK(U.remove("ALICE", &err));
    CHECK(!U.exists("ALICE"));
}

TEST(sysinfo_real) {
    CHECK(cpu_info().cores > 0);
    CHECK(mem_info().total > 0);
    CHECK(!kernel_version().empty());
    CHECK(!host_processes().empty());
    CHECK(parse_url("https://example.com:8443/a?b").port == 8443);
    CHECK(parse_url("http://x/").ok);
    CHECK(!parse_url("ftp://x/").ok);
}
