// DGE text: FreeType-rasterized glyphs with an LRU-free per-face cache (glyph sets are small).
#pragma once
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "math.hpp"

namespace dge {

struct Glyph {
    int w = 0, h = 0, left = 0, top = 0;  // bitmap size and bearing
    float advance = 0;
    std::vector<uint8_t> cov;             // 8-bit coverage, w*h
};

enum class FontStyle { Regular, Bold, Mono, MonoBold, Light };

class Font {
public:
    // Returns a shared font for a style and pixel size. Never null; if no font file is found the
    // returned font draws hollow boxes and reports ok() == false.
    static std::shared_ptr<Font> get(FontStyle style, int px);
    static std::shared_ptr<Font> ui(int px = 12) { return get(FontStyle::Regular, px); }
    static std::shared_ptr<Font> bold(int px = 12) { return get(FontStyle::Bold, px); }
    static std::shared_ptr<Font> mono(int px = 13) { return get(FontStyle::Mono, px); }
    static std::string font_path(FontStyle style);
    static size_t cached_glyphs();

    ~Font();
    bool ok() const { return face_ != nullptr; }
    int px() const { return px_; }
    int ascent() const { return ascent_; }
    int descent() const { return descent_; }
    int line_height() const { return line_h_; }
    const Glyph& glyph(uint32_t cp);
    float kerning(uint32_t a, uint32_t b);
    int measure(const std::string& utf8);
    // Byte index in utf8 of the character boundary nearest to pixel offset x.
    size_t hit(const std::string& utf8, int x);
    // Pixel x offset of byte index i.
    int offset_of(const std::string& utf8, size_t i);
    std::string elide(const std::string& utf8, int max_w);
    std::vector<std::string> wrap(const std::string& utf8, int max_w);

private:
    Font() = default;
    void* face_ = nullptr;  // FT_Face
    int px_ = 12, ascent_ = 10, descent_ = 3, line_h_ = 15;
    bool kern_ = false;
    std::unordered_map<uint32_t, Glyph> cache_;
};

// UTF-8 helpers.
uint32_t utf8_next(const std::string& s, size_t& i);
std::string utf8_encode(uint32_t cp);
size_t utf8_prev(const std::string& s, size_t i);

}  // namespace dge
