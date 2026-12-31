// Disc-layer test on synthetic discs written by the test itself (the framing, a directory and a two-word program; no
// game data): non-ASCII paths, a Latin-1 cue sheet, booting, and repairs with and without a matching block.
// usage: ioncore_disc_test <work dir>    (leaves "<work dir>/library/Test Disc.cue" behind for launcher smoke tests)
#include "ioncore/ioncore.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
namespace {
constexpr size_t RAW = 2352, BODY = 2048, CHUNK = 0x1000, BLOCK = 0x40000;
int failures = 0;
void check(bool ok, const char *what) { printf("%s: %s\n", ok ? "ok" : "FAIL", what); failures += !ok; }
void put16(std::vector<uint8_t> &v, size_t at, uint32_t x) { v[at] = (uint8_t)x; v[at + 1] = (uint8_t)(x >> 8); }
void put32(std::vector<uint8_t> &v, size_t at, uint32_t x) { put16(v, at, x); put16(v, at + 2, x >> 16); }
std::string u8(const fs::path &p) { const std::u8string s = p.u8string(); return std::string(s.begin(), s.end()); }

// One entry per tag; each program jumps to itself forever (goto 4:0010 at 4:0010) and differs only in its last word.
std::vector<uint8_t> make_disc(const std::vector<uint8_t> &tags) {
    const uint32_t per = BLOCK / BODY;
    std::vector<uint8_t> logical((2 + per * tags.size()) * BODY, 0), out;
    memcpy(&logical[BODY], "This is Hasbro property ", 24);
    put16(logical, BODY + 24, (uint32_t)tags.size());
    for (size_t i = 0; i < tags.size(); i++) {
        const size_t e = BODY + 26 + 42 * i, start = 2 + per * i;
        const std::string name = "test" + std::to_string(i) + ".bin";
        memcpy(&logical[e], name.data(), name.size());
        put32(logical, e + 32, (uint32_t)start);
        put16(logical, e + 40, BLOCK / 256);
        std::vector<uint8_t> mem(BLOCK, 0);
        put16(mem, 0x20, 0xFE84); put16(mem, 0x22, 0x0010);
        mem[BLOCK - 1] = tags[i];
        for (size_t k = 0; k < BLOCK / CHUNK; k++) memcpy(&logical[start * BODY + k * CHUNK], &mem[BLOCK - (k + 1) * CHUNK], CHUNK);   // stored in descending order
    }
    for (size_t n = 0; n < logical.size() / BODY; n++) {
        std::vector<uint8_t> s(RAW, 0);
        memset(s.data(), 0x5A, 40);
        put32(s, 40, (uint32_t)n << 16); put32(s, 44, ~((uint32_t)n << 16));
        memcpy(&s[48], &logical[n * BODY], BODY);
        uint32_t sum = 0;
        for (size_t i = 0; i < BODY; i += 2) sum += s[48 + i] | s[49 + i] << 8;
        put16(s, 48 + BODY, sum);
        out.insert(out.end(), s.begin(), s.end());
    }
    return out;
}
void write(const fs::path &p, const void *data, size_t n) {
    fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary);
    f.write(static_cast<const char *>(data), (std::streamsize)n);
}
void write_cue(const fs::path &p, const std::string &bin) {
    const std::string t = "FILE \"" + bin + "\" BINARY\r\n  TRACK 01 AUDIO\r\n    INDEX 01 00:00:00\r\n";
    write(p, t.data(), t.size());
}
int files_in(const fs::path &dir) { int n = 0; for (auto &e : fs::directory_iterator(dir)) n += e.is_regular_file(); return n; }
}  // namespace

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: ioncore_disc_test <work dir>\n"); return 2; }
    const fs::path dir(argv[1]);
    const std::vector<uint8_t> good = make_disc({1, 2});

    write(dir / "library" / "Test Disc.bin", good.data(), good.size());
    write_cue(dir / "library" / "Test Disc.cue", "Test Disc.bin");
    const ion::DiscInfo plain = ion::identify_disc(u8(dir / "library" / "Test Disc.cue"));
    check(plain.ok && plain.entries == 2 && plain.bad_checksums == 0 && plain.missing_sectors == 0, "a cue sheet with its bin");
    {
        ion::Console con;
        check(con.open(u8(dir / "library" / "Test Disc.cue")) && con.power_on(1), "boots");
        for (int i = 0; i < 30; i++) con.step_frame();
        check(con.frame() == 30 && !con.stopped(), "runs");
    }

    const fs::path uni = dir / fs::path(u8"Jos\u00e9 \u30c7\u30a3\u30b9\u30af");
    write(uni / fs::path(u8"\u00e9t\u00e9.bin"), good.data(), good.size());
    write_cue(uni / fs::path(u8"\u00e9t\u00e9.cue"), "\xc3\xa9t\xc3\xa9.bin");
    check(ion::identify_disc(u8(uni / fs::path(u8"\u00e9t\u00e9.bin"))).sha1 == plain.sha1, "a bin with a non-ASCII path");
    check(ion::identify_disc(u8(uni / fs::path(u8"\u00e9t\u00e9.cue"))).sha1 == plain.sha1, "a UTF-8 cue sheet with a non-ASCII path");
    write_cue(uni / "latin1.cue", "\xe9t\xe9.bin");
    check(ion::identify_disc(u8(uni / "latin1.cue")).sha1 == plain.sha1, "a Latin-1 cue sheet");
    write_cue(uni / "missing.cue", "\xff\xfe nowhere.bin");
    check(!ion::identify_disc(u8(uni / "missing.cue")).ok, "a cue sheet that names a missing file fails cleanly");

    auto damage = [&](std::vector<uint8_t> d, size_t sector) { d[sector * RAW + 48 + 100] ^= 0xFF; return d; };
    const std::vector<uint8_t> twin = damage(good, 40), lone = damage(good, 3);   // 40: the other program has the same block; 3: holds the tag, unique
    write(dir / "repairable" / "a.bin", twin.data(), twin.size());
    write(dir / "hopeless" / "b.bin", lone.data(), lone.size());
    check(ion::identify_disc(u8(dir / "repairable" / "a.bin")).bad_checksums == 1, "damage is counted");
    const ion::RepairReport r = ion::repair_disc(u8(dir / "repairable" / "a.bin"), {}, u8(dir / "out"));
    check(r.ok && r.damaged == 1 && r.repaired == 1 && r.sha1_after == plain.sha1 && ion::identify_disc(r.output).sha1 == plain.sha1, "a repair from the disc's own duplicate block");
    const int before = files_in(dir / "hopeless");
    const ion::RepairReport h = ion::repair_disc(u8(dir / "hopeless" / "b.bin"), {}, u8(dir / "hopeless"));
    check(h.ok && h.damaged == 1 && h.repaired == 0 && h.output.empty() && files_in(dir / "hopeless") == before, "a repair that can replace nothing writes no copy");
    printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
