#include "font.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <cstdlib>
#include <map>
#include <mutex>
#include <sys/stat.h>

namespace dge {

static FT_Library ft_lib() {
    static FT_Library lib = [] {
        FT_Library l = nullptr;
        if (FT_Init_FreeType(&l)) l = nullptr;
        return l;
    }();
    return lib;
}

static bool exists(const std::string& p) { struct stat st; return ::stat(p.c_str(), &st) == 0; }

std::string Font::font_path(FontStyle style) {
    const char* env = std::getenv("DOS_FONT_DIR");
    std::vector<std::string> dirs;
    if (env) dirs.push_back(env);
    dirs.push_back("/usr/share/fonts/truetype/dejavu");
    dirs.push_back("/usr/share/fonts/TTF");
    dirs.push_back("/usr/share/fonts/dejavu");
    const char* name = "DejaVuSans.ttf";
    switch (style) {
        case FontStyle::Bold: name = "DejaVuSans-Bold.ttf"; break;
        case FontStyle::Mono: name = "DejaVuSansMono.ttf"; break;
        case FontStyle::MonoBold: name = "DejaVuSansMono-Bold.ttf"; break;
        case FontStyle::Light: name = "DejaVuSans-ExtraLight.ttf"; break;
        default: break;
    }
    for (auto& d : dirs) {
        if (exists(d + "/" + name)) return d + "/" + name;
    }
    // Light falls back to regular, MonoBold to Mono.
    if (style == FontStyle::Light) return font_path(FontStyle::Regular);
    if (style == FontStyle::MonoBold) return font_path(FontStyle::Mono);
    return "";
}

static std::map<std::pair<int, int>, std::shared_ptr<Font>>& registry() {
    static std::map<std::pair<int, int>, std::shared_ptr<Font>> r;
    return r;
}

size_t Font::cached_glyphs() {
    size_t n = 0;
    for (auto& [k, f] : registry()) n += f->cache_.size();
    return n;
}

std::shared_ptr<Font> Font::get(FontStyle style, int px) {
    px = std::clamp(px, 6, 256);
    auto key = std::make_pair(int(style), px);
    auto& reg = registry();
    auto it = reg.find(key);
    if (it != reg.end()) return it->second;
    std::shared_ptr<Font> f(new Font());
    f->px_ = px;
    f->ascent_ = int(px * 0.8f + 0.5f);
    f->descent_ = int(px * 0.25f + 0.5f);
    f->line_h_ = f->ascent_ + f->descent_ + 1;
    std::string path = font_path(style);
    FT_Face face = nullptr;
    if (ft_lib() && !path.empty() && FT_New_Face(ft_lib(), path.c_str(), 0, &face) == 0) {
        FT_Set_Pixel_Sizes(face, 0, px);
        f->face_ = face;
        f->ascent_ = int(face->size->metrics.ascender >> 6);
        f->descent_ = int(-(face->size->metrics.descender >> 6));
        f->line_h_ = int(face->size->metrics.height >> 6);
        f->kern_ = FT_HAS_KERNING(face);
    }
    reg[key] = f;
    return f;
}

Font::~Font() {
    if (face_) FT_Done_Face(static_cast<FT_Face>(face_));
}

const Glyph& Font::glyph(uint32_t cp) {
    auto it = cache_.find(cp);
    if (it != cache_.end()) return it->second;
    Glyph g;
    FT_Face face = static_cast<FT_Face>(face_);
    bool rendered = false;
    if (face) {
        FT_UInt idx = FT_Get_Char_Index(face, cp);
        if (idx == 0 && cp != ' ') idx = FT_Get_Char_Index(face, 0xFFFD);
        if (FT_Load_Glyph(face, idx, FT_LOAD_TARGET_LIGHT) == 0 && FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL) == 0) {
            FT_Bitmap& bm = face->glyph->bitmap;
            g.w = int(bm.width); g.h = int(bm.rows);
            g.left = face->glyph->bitmap_left; g.top = face->glyph->bitmap_top;
            g.advance = face->glyph->advance.x / 64.0f;
            g.cov.resize(size_t(g.w) * g.h);
            for (int y = 0; y < g.h; y++)
                for (int x = 0; x < g.w; x++) g.cov[size_t(y) * g.w + x] = bm.buffer[y * bm.pitch + x];
            rendered = true;
        }
    }
    if (!rendered) {
        // Hollow box so missing fonts are visible rather than silently blank.
        g.w = std::max(3, px_ / 2); g.h = ascent_; g.left = 1; g.top = ascent_;
        g.advance = g.w + 2.0f;
        g.cov.assign(size_t(g.w) * g.h, 0);
        if (cp != ' ')
            for (int y = 0; y < g.h; y++)
                for (int x = 0; x < g.w; x++)
                    if (x == 0 || y == 0 || x == g.w - 1 || y == g.h - 1) g.cov[size_t(y) * g.w + x] = 255;
    }
    return cache_.emplace(cp, std::move(g)).first->second;
}

float Font::kerning(uint32_t a, uint32_t b) {
    if (!kern_ || !face_) return 0;
    FT_Face face = static_cast<FT_Face>(face_);
    FT_Vector k;
    if (FT_Get_Kerning(face, FT_Get_Char_Index(face, a), FT_Get_Char_Index(face, b), FT_KERNING_DEFAULT, &k)) return 0;
    return k.x / 64.0f;
}

int Font::measure(const std::string& s) { return offset_of(s, s.size()); }

int Font::offset_of(const std::string& s, size_t end) {
    float x = 0;
    uint32_t prev = 0;
    size_t i = 0;
    while (i < s.size() && i < end) {
        uint32_t cp = utf8_next(s, i);
        if (cp == '\t') { x += glyph(' ').advance * 4; prev = 0; continue; }
        x += kerning(prev, cp) + glyph(cp).advance;
        prev = cp;
    }
    return int(x + 0.5f);
}

size_t Font::hit(const std::string& s, int px) {
    float x = 0;
    size_t i = 0;
    while (i < s.size()) {
        size_t start = i;
        uint32_t cp = utf8_next(s, i);
        float adv = cp == '\t' ? glyph(' ').advance * 4 : glyph(cp).advance;
        if (px < x + adv / 2) return start;
        x += adv;
    }
    return s.size();
}

std::string Font::elide(const std::string& s, int max_w) {
    if (measure(s) <= max_w) return s;
    const std::string dots = "\xE2\x80\xA6";  // ellipsis
    int dw = measure(dots);
    size_t i = 0, last = 0;
    float x = 0;
    while (i < s.size()) {
        size_t start = i;
        uint32_t cp = utf8_next(s, i);
        x += glyph(cp).advance;
        if (x + dw > max_w) { last = start; break; }
        last = i;
    }
    return s.substr(0, last) + dots;
}

std::vector<std::string> Font::wrap(const std::string& s, int max_w) {
    std::vector<std::string> lines;
    size_t pos = 0;
    while (pos <= s.size()) {
        size_t nl = s.find('\n', pos);
        std::string para = s.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
        std::string line;
        size_t i = 0;
        while (i < para.size()) {
            size_t sp = para.find(' ', i);
            std::string word = para.substr(i, sp == std::string::npos ? std::string::npos : sp - i + 1);
            if (!line.empty() && measure(line + word) > max_w) {
                while (!line.empty() && line.back() == ' ') line.pop_back();
                lines.push_back(line);
                line.clear();
            }
            // Hard-break a single word that is wider than the line.
            while (measure(word) > max_w && word.size() > 1) {
                size_t cut = std::max<size_t>(1, hit(word, max_w));
                lines.push_back(word.substr(0, cut));
                word = word.substr(cut);
            }
            line += word;
            if (sp == std::string::npos) break;
            i = sp + 1;
        }
        while (!line.empty() && line.back() == ' ') line.pop_back();
        lines.push_back(line);
        if (nl == std::string::npos) break;
        pos = nl + 1;
    }
    return lines;
}

uint32_t utf8_next(const std::string& s, size_t& i) {
    uint8_t c = uint8_t(s[i++]);
    if (c < 0x80) return c;
    int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    uint32_t cp = c & (0x3F >> n);
    for (int k = 0; k < n && i < s.size(); k++) {
        uint8_t d = uint8_t(s[i]);
        if ((d & 0xC0) != 0x80) return 0xFFFD;
        cp = cp << 6 | (d & 0x3F);
        i++;
    }
    return n == 0 ? 0xFFFD : cp;
}

size_t utf8_prev(const std::string& s, size_t i) {
    if (i == 0) return 0;
    i--;
    while (i > 0 && (uint8_t(s[i]) & 0xC0) == 0x80) i--;
    return i;
}

std::string utf8_encode(uint32_t cp) {
    std::string o;
    if (cp < 0x80) o += char(cp);
    else if (cp < 0x800) { o += char(0xC0 | cp >> 6); o += char(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { o += char(0xE0 | cp >> 12); o += char(0x80 | (cp >> 6 & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
    else { o += char(0xF0 | cp >> 18); o += char(0x80 | (cp >> 12 & 0x3F)); o += char(0x80 | (cp >> 6 & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
    return o;
}

}  // namespace dge
