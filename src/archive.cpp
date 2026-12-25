// SPDX-License-Identifier: MPL-2.0
#include "viceframework.hpp"
#include <fstream>
#include <memory>
#include <sstream>
namespace vf {
namespace {
// ZIP "store" method. Use only declared files, fixed timestamps and ASCII
// relative names. Never recurse through the creator's working directory.
constexpr auto crcTable() {
    std::array<Id, 256> entries{};
    for (Id i = 0; i < 256; i++) {
        Id c = i;
        for (int bit = 0; bit < 8; bit++)
            c = (c >> 1) ^ ((c & 1) ? 0xedb88320u : 0u);
        entries[i] = c;
    }
    return entries;
}
struct Member {
    std::string name;
    Id length = 0, offset = 0, crc = 0;
};
class Archive {
    fs::path file_;
    FILE* out_ = nullptr;
    std::vector<Member> members_;
    Id offset_ = 0;
    void put(const void* ptr, size_t n) {
        need(n <= UINT32_MAX - offset_ && std::fwrite(ptr, 1, n, out_) == n, "archive write failed");
        offset_ += Id(n);
    }
    void word(Id n) {
        const unsigned char buf[] = {static_cast<unsigned char>(n), static_cast<unsigned char>(n >> 8)};
        put(buf, 2);
    }
    void dword(Id n) {
        word(n);
        word(n >> 16);
    }
    void header(const Member& m, bool directory) {
        if (directory) {
            dword(0x02014b50);
            word(20);
        } else
            dword(0x04034b50);
        word(20);
        word(8);
        word(0);
        word(0);
        word(33);
        dword(directory ? m.crc : 0);
        dword(directory ? m.length : 0);
        dword(directory ? m.length : 0);
        word(Id(m.name.size()));
        word(0);
        if (directory) {
            word(0);
            word(0);
            word(0);
            dword(0);
            dword(m.offset);
        }
        put(m.name.data(), m.name.size());
    }

  public:
    explicit Archive(const fs::path& file) : file_(file) {
        need(file.extension() == ".zip" && plainDir(file.parent_path()),
             "use a new .zip file in an existing folder");
#ifdef _WIN32
        if (_wfopen_s(&out_, file.c_str(), L"wbx")) out_ = nullptr;
#else
        out_ = std::fopen(file.c_str(), "wbx");
#endif
        need(out_ != nullptr, "cannot create ZIP (existing files are never overwritten)");
    }
    Archive(const Archive&) = delete;
    ~Archive() {
        if (out_) {
            std::fclose(out_);
            std::error_code ec;
            fs::remove(file_, ec);
        }
    }
    void add(const std::string& name, std::istream& source, std::uintmax_t size) {
        need(size && size <= 64u * 1024 * 1024 && name.size() <= 250, "invalid ZIP member");
        auto& m = members_.emplace_back(Member{name, Id(size), offset_});
        header(m, false);
        static constexpr auto table = crcTable();
        Id crc = 0xffffffff;
        std::array<unsigned char, 32768> buf{};
        size_t remain = m.length;
        while (remain) {
            auto n = std::min(remain, buf.size());
            need(bool(source.read(reinterpret_cast<char*>(buf.data()), std::streamsize(n))),
                 "pack file was truncated");
            for (size_t j = 0; j < n; j++)
                crc = (crc >> 8) ^ table[(crc ^ buf[j]) & 255u];
            put(buf.data(), n);
            remain -= n;
        }
        need(source.peek() == std::char_traits<char>::eof() && source.eof(),
             "pack file changed during export");
        m.crc = crc ^ 0xffffffff;
        dword(0x08074b50);
        dword(m.crc);
        dword(m.length);
        dword(m.length);
    }
    void finish() {
        const auto start = offset_;
        for (auto& m : members_)
            header(m, true);
        const auto n = offset_ - start;
        dword(0x06054b50);
        word(0);
        word(0);
        word(Id(members_.size()));
        word(Id(members_.size()));
        dword(n);
        dword(start);
        word(0);
        need(std::fflush(out_) == 0, "cannot flush ZIP");
        auto* fp = std::exchange(out_, nullptr);
        if (std::fclose(fp)) {
            std::error_code ec;
            fs::remove(file_, ec);
            throw Error("cannot close ZIP");
        }
    }
};
} // namespace
size_t writeArchive(const fs::path& dir, const fs::path& target) {
    auto p = readPack(dir);
    auto lib = resolve({p});
    if (!lib.errors.empty()) throw Error(lib.errors.front());
    const auto path = p.dir / "wardrobe.json";
    const auto data = readText(path);
    auto latest = parse(data, p.dir);
    need(latest.id == p.id && latest.models.size() == p.models.size(), "manifest changed during export");
    for (auto& [key, model] : latest.models)
        need(p.models.count(key) != 0, "model list changed during export");
    Archive output(fs::absolute(target).lexically_normal());
    const std::string prefix = "plugins/ViceFramework/packs/" + p.id + "/";
    std::istringstream input(data);
    output.add(prefix + "wardrobe.json", input, data.size());
    size_t n = 1;
    for (const auto& [key, model] : p.models) {
        validateModel(model);
        for (const auto& asset : model.files) {
            std::ifstream file(asset.path, std::ios::binary);
            output.add(prefix + "models/" + asset.stem + ".zdd", file, asset.size);
            ++n;
        }
    }
    output.finish();
    return n;
}
} // namespace vf
