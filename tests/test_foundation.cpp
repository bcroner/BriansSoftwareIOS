// SPDX-License-Identifier: AGPL-3.0-or-later
#include "check.hpp"
#include "foundationclean/backup.hpp"
#include "foundationclean/child_process.hpp"
#include "foundationclean/foundationclean.hpp"
#include "foundationclean/plugin_loader.hpp"

#include <chrono>
#include <fstream>
#include <unistd.h>

using namespace foundationclean;
namespace fs = std::filesystem;

namespace {
void run_to_end(ChildProcess& p) {
    while (!p.poll()) usleep(1000);
}
} // namespace

TEST(json_accepts_any_layout) {
    JsonMap m;
    CHECK(parse_flat_json(R"({"a":"x","b":true,"c":-1.5e3,"d":["p","q"],"e":[]})", m));
    CHECK_EQ(m["a"], "x");
    CHECK_EQ(m["b"], "true");
    CHECK_EQ(m["c"], "-1.5e3");
    CHECK_EQ(m["d"], "p\nq");
    CHECK_EQ(m["e"], "");
    CHECK(parse_flat_json(" { } ", m));
    CHECK(m.empty());
}

TEST(json_rejects_broken_input_and_keeps_old_value) {
    JsonMap m{{"keep", "me"}};
    for (const char* bad : {"", "{", "[]", R"({"a")", R"({"a":})", R"({"a":"b" "c":"d"})", R"({"a":"unterminated})", R"({"a":"\q"})", R"({"a":"\u12"})", R"({"a":{"b":1}})", R"({"a":1} x)", R"({"a":1,})"}) {
        CHECK(!parse_flat_json(bad, m));
    }
    CHECK_EQ(m["keep"], "me");
}

TEST(defaults_round_trip_awkward_strings) {
    TempDir t;
    const std::string nasty = "quote \" back\\slash \n tab\t colon: comma, {brace} \x01 caf\xC3\xA9 ";
    {
        UserDefaultsClean d(t.path / "a" / "b.json");
        d.set_string("k:\"1\"", nasty);
        d.set_bool("yes", true);
        d.set_double("half", 0.5);
        CHECK(d.save());
    }
    UserDefaultsClean d(t.path / "a" / "b.json");
    CHECK_EQ(d.get_string("k:\"1\""), nasty);
    CHECK(d.get_bool("yes"));
    CHECK_EQ(d.get_double("half"), 0.5);
    CHECK_EQ(d.get_double("k:\"1\"", 7.0), 7.0);
}

TEST(defaults_read_files_written_by_older_versions) {
    TempDir t;
    std::ofstream(t.path / "old.json") << "{\n  \"steps\": \"6420.000000\",\n  \"wifi_enabled\": \"true\"\n}\n";
    UserDefaultsClean d(t.path / "old.json");
    CHECK_EQ(d.get_double("steps"), 6420.0);
    CHECK(d.get_bool("wifi_enabled"));
}

TEST(unicode_escapes_decode) {
    JsonMap m;
    CHECK(parse_flat_json(R"({"s":"\u00e9 \u20ac \ud83d\ude00"})", m));
    CHECK_EQ(m["s"], "\xC3\xA9 \xE2\x82\xAC \xF0\x9F\x98\x80");
    CHECK(!parse_flat_json(R"({"s":"\ud83d"})", m));
}

TEST(bundle_ids_cannot_escape_the_sandbox) {
    TempDir t;
    SandboxedBundleLoader loader(t.path / "root");
    CHECK(is_valid_bundle_id("com.example.my-app_2"));
    for (const char* bad : {"", ".", "..", "../evil", "a/b", "/abs", "a..b", ".hidden", "trailing.", "sp ace", "nul\n"}) {
        CHECK(!is_valid_bundle_id(bad));
        fs::path c = fs::weakly_canonical(loader.container_for(bad));
        CHECK_EQ(c.parent_path().string(), (t.path / "root").string());
    }
}

TEST(file_names_stay_in_their_directory) {
    CHECK_EQ(safe_file_name("../../etc/passwd"), "_.._etc_passwd");
    CHECK_EQ(safe_file_name("  hello.txt "), "hello.txt");
    CHECK_EQ(safe_file_name(".."), "");
    CHECK_EQ(safe_file_name("\n"), "_");
    CHECK(safe_file_name(std::string(500, 'x')).size() <= 120);
    CHECK_EQ(safe_file_name(std::string(119, 'x') + "\xC3\xA9"), std::string(119, 'x')); // no half characters
}

TEST(manifest_parsing) {
    TempDir t;
    SandboxedBundleLoader loader(t.path / "root");
    fs::create_directories(t.path / "A.bsapp");
    auto write = [&](const char* s) { std::ofstream(t.path / "A.bsapp" / "Manifest.json") << s; };
    write(R"({"bundle_id":"com.a.b","display_name":"A","accent_rgba":"0xFF112233","in_dock":true,"entitlements":["net","files"]})");
    auto m = loader.load_manifest(t.path / "A.bsapp");
    CHECK(m.has_value());
    if (!m) return;
    CHECK_EQ(m->accent_rgba, 0xFF112233u);
    CHECK(m->in_dock);
    CHECK_EQ(m->entitlements.size(), size_t{2});
    write(R"({"bundle_id":"com.a.b","display_name":"A","accent_rgba":"not a number"})"); // used to throw
    CHECK(loader.load_manifest(t.path / "A.bsapp").has_value());
    write(R"({"bundle_id":"../x","display_name":"A"})");
    CHECK(!loader.load_manifest(t.path / "A.bsapp").has_value());
}

TEST(port_bus_delivers_in_order) {
    PortBus bus;
    CHECK(!bus.send_text("a", "nowhere", "t", "x"));
    bus.register_port("p");
    bus.send_text("a", "p", "t", "1");
    bus.send_text("a", "p", "t", "2");
    CHECK_EQ(bus.pending_count("p"), size_t{2});
    auto first = bus.receive("p");
    CHECK(first && first->payload == std::vector<uint8_t>{'1'});
    bus.receive("p");
    CHECK(!bus.receive("p").has_value());
}

TEST(child_process_passes_arguments_literally) {
    ChildProcess p;
    CHECK(p.start({"/bin/echo", "$(id) `id` \"; rm -rf x"}, "", 5.0, 1000));
    run_to_end(p);
    CHECK_EQ(p.output(), "$(id) `id` \"; rm -rf x\n");
    CHECK_EQ(p.exit_code(), 0);
}

TEST(child_process_limits) {
    ChildProcess p;
    CHECK(p.start({"/bin/sh", "-c", "exit 3"}, "", 5.0, 100));
    run_to_end(p);
    CHECK_EQ(p.exit_code(), 3);

    p.start({"/no/such/program"}, "", 5.0, 100);
    run_to_end(p);
    CHECK_EQ(p.exit_code(), 127);

    auto t0 = std::chrono::steady_clock::now();
    p.start({"/bin/sh", "-c", "sleep 30"}, "", 0.2, 100);
    run_to_end(p);
    CHECK(p.timed_out());
    p.start({"/bin/sh", "-c", "yes"}, "", 20.0, 5000);
    run_to_end(p);
    CHECK(p.truncated());
    CHECK_EQ(p.output().size(), size_t{5000});
    CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(10));

    p.start_function([](int fd) { return write(fd, "hi", 2) == 2 ? 0 : 1; }, 5.0, 100);
    run_to_end(p);
    CHECK_EQ(p.output(), "hi");
    CHECK_EQ(ChildProcess::active_count(), 0);
}

TEST(backup_and_restore_replace_everything) {
    TempDir t;
    fs::path root = t.path / "sandbox", backups = t.path / "backups";
    write_file_atomic(root / "app" / "a.txt", "one");
    std::string name = create_backup(root, backups);
    CHECK(!name.empty());
    std::string second = create_backup(root, backups); // same second: must not merge
    CHECK(second != name && !second.empty());
    CHECK_EQ(list_backups(backups).size(), size_t{2});

    write_file_atomic(root / "app" / "a.txt", "two");
    write_file_atomic(root / "app" / "later.txt", "x");
    CHECK(restore_backup(root, backups, name));
    CHECK_EQ(read_file(root / "app" / "a.txt").value_or(""), "one");
    CHECK(!fs::exists(root / "app" / "later.txt"));
    CHECK(!restore_backup(root, backups, "../sandbox"));
    CHECK(create_backup(t.path / "missing", backups).empty());
    CHECK_EQ(list_backups(backups).size(), size_t{2});
}

TEST(plugin_registration_checks_descriptors) {
    TempDir t;
    SandboxedBundleLoader sandbox(t.path);
    DynamicBsAppLoader loader(sandbox);
    static int launches, stops;
    launches = stops = 0;
    BsAppDescriptor d{1, "com.x.y", "X", 0, false, [](const BsAppHostContext*) { ++launches; }, nullptr, [](const BsAppHostContext*) { ++stops; }};
    BsAppDescriptor future = d, evil = d;
    future.abi_version = 99;
    evil.bundle_id = "../../x";
    CHECK(!loader.register_builtin(&future));
    CHECK(!loader.register_builtin(&evil));
    CHECK(!loader.register_builtin(nullptr));
    CHECK(loader.register_builtin(&d));
    CHECK(!loader.register_builtin(&d));
    auto* p = loader.find_by_bundle_id("com.x.y");
    CHECK(p != nullptr);
    BsAppHostContext ctx{};
    p->launch(ctx);
    p->launch(ctx);
    p->terminate(ctx);
    p->terminate(ctx);
    CHECK_EQ(launches, 1);
    CHECK_EQ(stops, 1);
}

TEST(plugin_scan_reports_bad_bundles) {
    TempDir t;
    SandboxedBundleLoader sandbox(t.path / "root");
    DynamicBsAppLoader loader(sandbox);
    fs::create_directories(t.path / "apps" / "Empty.bsapp");
    fs::create_directories(t.path / "apps" / "Junk.bsapp");
    std::ofstream(t.path / "apps" / "Junk.bsapp" / "x.so") << "not elf";
    std::ofstream(t.path / "apps" / "Junk.bsapp" / "x.dylib") << "not mach-o";
    CHECK_EQ(loader.scan_and_load(t.path / "apps"), size_t{0});
    CHECK_EQ(loader.errors().size(), size_t{2});
}
