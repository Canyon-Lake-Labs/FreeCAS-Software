// DGE image filters and file formats.
#include "image.hpp"

#include <png.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace dge {

Mat4 Mat4::normal_matrix() const {
    // Inverse-transpose of upper 3x3 via cofactors.
    float a = at(0, 0), b = at(0, 1), c = at(0, 2);
    float d = at(1, 0), e = at(1, 1), f = at(1, 2);
    float g = at(2, 0), h = at(2, 1), i = at(2, 2);
    float A = e * i - f * h, B = -(d * i - f * g), C = d * h - e * g;
    float D = -(b * i - c * h), E = a * i - c * g, F = -(a * h - b * g);
    float G = b * f - c * e, H = -(a * f - c * d), I = a * e - b * d;
    float det = a * A + b * B + c * C;
    float k = std::fabs(det) > 1e-12f ? 1.0f / det : 0.0f;
    Mat4 o;
    // inverse = adj^T / det; inverse-transpose = cofactor matrix / det
    o.at(0, 0) = A * k; o.at(0, 1) = B * k; o.at(0, 2) = C * k;
    o.at(1, 0) = D * k; o.at(1, 1) = E * k; o.at(1, 2) = F * k;
    o.at(2, 0) = G * k; o.at(2, 1) = H * k; o.at(2, 2) = I * k;
    return o;
}

static inline int wrapi(int v, int n) { v %= n; return v < 0 ? v + n : v; }

uint32_t Image::sample_nearest(float u, float v, bool wrap) const {
    if (empty()) return 0;
    int x = int(std::floor(u * w_)), y = int(std::floor(v * h_));
    if (wrap) { x = wrapi(x, w_); y = wrapi(y, h_); }
    else { x = std::clamp(x, 0, w_ - 1); y = std::clamp(y, 0, h_ - 1); }
    return px_[size_t(y) * w_ + x];
}

uint32_t Image::sample(float u, float v, bool wrap) const {
    if (empty()) return 0;
    float fx = u * w_ - 0.5f, fy = v * h_ - 0.5f;
    int x0 = int(std::floor(fx)), y0 = int(std::floor(fy));
    uint32_t tx = uint32_t((fx - x0) * 255), ty = uint32_t((fy - y0) * 255);
    int x1 = x0 + 1, y1 = y0 + 1;
    if (wrap) { x0 = wrapi(x0, w_); x1 = wrapi(x1, w_); y0 = wrapi(y0, h_); y1 = wrapi(y1, h_); }
    else {
        x0 = std::clamp(x0, 0, w_ - 1); x1 = std::clamp(x1, 0, w_ - 1);
        y0 = std::clamp(y0, 0, h_ - 1); y1 = std::clamp(y1, 0, h_ - 1);
    }
    uint32_t a = px_[size_t(y0) * w_ + x0], b = px_[size_t(y0) * w_ + x1];
    uint32_t c = px_[size_t(y1) * w_ + x0], d = px_[size_t(y1) * w_ + x1];
    return lerp_px(lerp_px(a, b, tx), lerp_px(c, d, tx), ty);
}

Image Image::scaled(int nw, int nh) const {
    Image o(nw, nh);
    if (empty() || nw <= 0 || nh <= 0) return o;
    if (nw <= w_ && nh <= h_) {
        // Box-filter downscale: average all source pixels covering each destination pixel.
        for (int y = 0; y < nh; y++) {
            int sy0 = y * h_ / nh, sy1 = std::max(sy0 + 1, (y + 1) * h_ / nh);
            for (int x = 0; x < nw; x++) {
                int sx0 = x * w_ / nw, sx1 = std::max(sx0 + 1, (x + 1) * w_ / nw);
                uint64_t s[4] = {0, 0, 0, 0};
                int n = 0;
                for (int yy = sy0; yy < sy1; yy++)
                    for (int xx = sx0; xx < sx1; xx++) {
                        uint32_t p = px_[size_t(yy) * w_ + xx];
                        s[0] += p >> 24; s[1] += (p >> 16) & 255; s[2] += (p >> 8) & 255; s[3] += p & 255;
                        n++;
                    }
                o.row(y)[x] = uint32_t(s[0] / n) << 24 | uint32_t(s[1] / n) << 16 | uint32_t(s[2] / n) << 8 | uint32_t(s[3] / n);
            }
        }
    } else {
        for (int y = 0; y < nh; y++)
            for (int x = 0; x < nw; x++)
                o.row(y)[x] = sample((x + 0.5f) / nw, (y + 0.5f) / nh, false);
    }
    return o;
}

Image Image::crop(Rect r) const {
    r = r.intersect(bounds());
    Image o(r.w, r.h);
    for (int y = 0; y < r.h; y++) std::memcpy(o.row(y), row(r.y + y) + r.x, size_t(r.w) * 4);
    return o;
}

// One horizontal box pass of radius r over a line of n pixels with stride.
static void box_line(uint32_t* p, int n, int stride, int r, std::vector<uint32_t>& tmp) {
    tmp.resize(n);
    for (int i = 0; i < n; i++) tmp[i] = p[size_t(i) * stride];
    uint32_t s[4] = {0, 0, 0, 0};
    int win = 2 * r + 1;
    auto add = [&](uint32_t px, int sign) {
        s[0] += sign * int(px >> 24); s[1] += sign * int((px >> 16) & 255);
        s[2] += sign * int((px >> 8) & 255); s[3] += sign * int(px & 255);
    };
    auto at = [&](int i) { return tmp[std::clamp(i, 0, n - 1)]; };
    for (int i = -r; i <= r; i++) add(at(i), 1);
    for (int i = 0; i < n; i++) {
        const uint32_t h = uint32_t(win / 2);
        p[size_t(i) * stride] = (s[0] + h) / win << 24 | (s[1] + h) / win << 16 | (s[2] + h) / win << 8 | (s[3] + h) / win;
        add(at(i - r), -1);
        add(at(i + r + 1), 1);
    }
}

void Image::blur(int radius) {
    if (radius <= 0 || empty()) return;
    std::vector<uint32_t> tmp;
    for (int pass = 0; pass < 3; pass++) {
        for (int y = 0; y < h_; y++) box_line(row(y), w_, 1, radius, tmp);
        for (int x = 0; x < w_; x++) box_line(px_.data() + x, h_, w_, radius, tmp);
    }
}

void Image::tint(float mul) {
    for (auto& p : px_) {
        uint32_t a = p >> 24;
        auto M = [&](uint32_t c) { return std::min<uint32_t>(a, uint32_t(c * mul + 0.5f)); };
        p = a << 24 | M((p >> 16) & 255) << 16 | M((p >> 8) & 255) << 8 | M(p & 255);
    }
}

void Image::desaturate(float amount) {
    for (auto& p : px_) {
        float r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
        float l = 0.2126f * r + 0.7152f * g + 0.0722f * b;
        auto D = [&](float c) { return uint32_t(c + (l - c) * amount + 0.5f); };
        p = (p & 0xFF000000) | D(r) << 16 | D(g) << 8 | D(b);
    }
}

void Image::flip_vertical() {
    for (int y = 0; y < h_ / 2; y++) std::swap_ranges(row(y), row(y) + w_, row(h_ - 1 - y));
}

std::vector<uint8_t> Image::rgba_straight() const {
    std::vector<uint8_t> out(px_.size() * 4);
    for (size_t i = 0; i < px_.size(); i++) {
        Color c = unpremul(px_[i]);
        out[i * 4] = c.r; out[i * 4 + 1] = c.g; out[i * 4 + 2] = c.b; out[i * 4 + 3] = c.a;
    }
    return out;
}

Image Image::from_rgba_straight(int w, int h, const uint8_t* s) {
    Image o(w, h);
    for (size_t i = 0; i < size_t(w) * h; i++) o.px_[i] = Color(s[i * 4], s[i * 4 + 1], s[i * 4 + 2], s[i * 4 + 3]).premul();
    return o;
}

// ---- file formats -------------------------------------------------------------------------
static bool fail(std::string* err, const std::string& m) { if (err) *err = m; return false; }

static bool read_all(const std::string& path, std::string& data) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream s;
    s << f.rdbuf();
    data = s.str();
    return true;
}

static bool load_png_mem(const std::string& data, Image& out, std::string* err) {
    png_image img;
    std::memset(&img, 0, sizeof img);
    img.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&img, data.data(), data.size())) return fail(err, img.message);
    img.format = PNG_FORMAT_RGBA;
    if (img.width > 16384 || img.height > 16384) { png_image_free(&img); return fail(err, "PNG too large"); }
    std::vector<uint8_t> buf(PNG_IMAGE_SIZE(img));
    if (!png_image_finish_read(&img, nullptr, buf.data(), 0, nullptr)) return fail(err, img.message);
    out = Image::from_rgba_straight(int(img.width), int(img.height), buf.data());
    return true;
}

static bool load_ppm(const std::string& d, Image& out, std::string* err) {
    std::istringstream s(d);
    std::string magic;
    s >> magic;
    auto next = [&]() {
        int v = 0;
        while (s >> std::ws && s.peek() == '#') { std::string line; std::getline(s, line); }
        s >> v;
        return v;
    };
    int w = next(), h = next(), mx = next();
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384 || mx <= 0 || mx > 255) return fail(err, "unsupported PPM header");
    out.resize(w, h);
    if (magic == "P6") {
        s.get();
        std::string raw(size_t(w) * h * 3, '\0');
        s.read(&raw[0], raw.size());
        if (size_t(s.gcount()) != raw.size()) return fail(err, "truncated PPM");
        for (size_t i = 0; i < size_t(w) * h; i++)
            out.data()[i] = Color(uint8_t(raw[i * 3] * 255 / mx), uint8_t(raw[i * 3 + 1] * 255 / mx), uint8_t(raw[i * 3 + 2] * 255 / mx)).premul();
    } else if (magic == "P3") {
        for (size_t i = 0; i < size_t(w) * h; i++) {
            int r = next(), g = next(), b = next();
            out.data()[i] = Color(uint8_t(r * 255 / mx), uint8_t(g * 255 / mx), uint8_t(b * 255 / mx)).premul();
        }
    } else return fail(err, "not a PPM");
    return true;
}

static uint32_t le32(const std::string& d, size_t o) {
    return uint8_t(d[o]) | uint8_t(d[o + 1]) << 8 | uint8_t(d[o + 2]) << 16 | uint32_t(uint8_t(d[o + 3])) << 24;
}
static uint16_t le16(const std::string& d, size_t o) { return uint16_t(uint8_t(d[o]) | uint8_t(d[o + 1]) << 8); }

static bool load_bmp(const std::string& d, Image& out, std::string* err) {
    if (d.size() < 54) return fail(err, "truncated BMP");
    uint32_t off = le32(d, 10), comp = le32(d, 30);
    int w = int(le32(d, 18)), h = int(le32(d, 22)), bpp = le16(d, 28);
    bool topdown = h < 0;
    h = std::abs(h);
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384) return fail(err, "bad BMP size");
    if ((bpp != 24 && bpp != 32) || (comp != 0 && comp != 3)) return fail(err, "only 24/32-bit uncompressed BMP supported");
    size_t stride = (size_t(w) * (bpp / 8) + 3) & ~size_t(3);
    if (off + stride * h > d.size()) return fail(err, "truncated BMP data");
    out.resize(w, h);
    for (int y = 0; y < h; y++) {
        const uint8_t* src = reinterpret_cast<const uint8_t*>(d.data()) + off + stride * (topdown ? y : h - 1 - y);
        for (int x = 0; x < w; x++) {
            const uint8_t* p = src + x * (bpp / 8);
            uint8_t a = bpp == 32 ? p[3] : 255;
            if (bpp == 32 && comp == 0) a = 255;  // BI_RGB 32-bit: alpha byte is reserved
            out.row(y)[x] = Color(p[2], p[1], p[0], a).premul();
        }
    }
    return true;
}

static bool load_tga(const std::string& d, Image& out, std::string* err) {
    if (d.size() < 18) return fail(err, "truncated TGA");
    int idlen = uint8_t(d[0]), type = uint8_t(d[2]), w = le16(d, 12), h = le16(d, 14), bpp = uint8_t(d[16]);
    bool top = uint8_t(d[17]) & 0x20;
    if (type != 2 || (bpp != 24 && bpp != 32)) return fail(err, "only uncompressed truecolor TGA supported");
    size_t off = 18 + idlen, n = size_t(w) * h * (bpp / 8);
    if (off + n > d.size() || w == 0 || h == 0) return fail(err, "truncated TGA data");
    out.resize(w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const uint8_t* p = reinterpret_cast<const uint8_t*>(d.data()) + off + (size_t(y) * w + x) * (bpp / 8);
            out.row(top ? y : h - 1 - y)[x] = Color(p[2], p[1], p[0], bpp == 32 ? p[3] : 255).premul();
        }
    return true;
}

bool load_image(const std::string& path, Image& out, std::string* err) {
    std::string d;
    if (!read_all(path, d)) return fail(err, "cannot read " + path);
    if (d.size() >= 8 && d.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0) return load_png_mem(d, out, err);
    if (d.size() >= 2 && d[0] == 'B' && d[1] == 'M') return load_bmp(d, out, err);
    if (d.size() >= 2 && d[0] == 'P' && (d[1] == '3' || d[1] == '6')) return load_ppm(d, out, err);
    std::string ext = path.size() > 4 ? path.substr(path.size() - 4) : "";
    for (auto& c : ext) c = char(std::tolower(c));
    if (ext == ".tga") return load_tga(d, out, err);
    if (d.size() >= 3 && uint8_t(d[0]) == 0xFF && uint8_t(d[1]) == 0xD8) return fail(err, "JPEG decoding is not supported (no decoder linked)");
    if (d.size() >= 3 && d.compare(0, 3, "GIF") == 0) return fail(err, "GIF decoding is not supported");
    return fail(err, "unrecognized image format");
}

bool encode_png(const Image& img, std::string& out) {
    png_image p;
    std::memset(&p, 0, sizeof p);
    p.version = PNG_IMAGE_VERSION;
    p.width = img.w(); p.height = img.h(); p.format = PNG_FORMAT_RGBA;
    auto rgba = img.rgba_straight();
    png_alloc_size_t sz = 0;
    if (!png_image_write_to_memory(&p, nullptr, &sz, 0, rgba.data(), 0, nullptr)) return false;
    out.resize(sz);
    return png_image_write_to_memory(&p, &out[0], &sz, 0, rgba.data(), 0, nullptr) != 0;
}

static bool write_bin(const std::string& path, const std::string& d, std::string* err) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return fail(err, "cannot write " + path);
    f.write(d.data(), d.size());
    return bool(f) || fail(err, "write failed");
}

bool save_png(const std::string& path, const Image& img, std::string* err) {
    std::string d;
    if (!encode_png(img, d)) return fail(err, "PNG encode failed");
    return write_bin(path, d, err);
}

bool save_ppm(const std::string& path, const Image& img, std::string* err) {
    std::string d = "P6\n" + std::to_string(img.w()) + " " + std::to_string(img.h()) + "\n255\n";
    for (int y = 0; y < img.h(); y++)
        for (int x = 0; x < img.w(); x++) {
            Color c = unpremul(img.get(x, y));
            d += char(c.r); d += char(c.g); d += char(c.b);
        }
    return write_bin(path, d, err);
}

bool save_bmp(const std::string& path, const Image& img, std::string* err) {
    uint32_t stride = uint32_t(img.w()) * 4, size = 54 + stride * img.h();
    std::string d(54, '\0');
    auto p32 = [&](size_t o, uint32_t v) { for (int i = 0; i < 4; i++) d[o + i] = char(v >> (8 * i)); };
    d[0] = 'B'; d[1] = 'M';
    p32(2, size); p32(10, 54); p32(14, 40); p32(18, img.w()); p32(22, uint32_t(-img.h()));
    d[26] = 1; d[28] = 32; p32(34, stride * img.h());
    for (int y = 0; y < img.h(); y++)
        for (int x = 0; x < img.w(); x++) {
            Color c = unpremul(img.get(x, y));
            d += char(c.b); d += char(c.g); d += char(c.r); d += char(255);
        }
    return write_bin(path, d, err);
}

}  // namespace dge
