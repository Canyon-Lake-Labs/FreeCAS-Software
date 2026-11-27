// DGE images: premultiplied ARGB pixel buffers plus file I/O and filters.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "math.hpp"

namespace dge {

class Image {
public:
    Image() = default;
    Image(int w, int h, uint32_t fill = 0) { resize(w, h, fill); }
    void resize(int w, int h, uint32_t fill = 0) { w_ = std::max(0, w); h_ = std::max(0, h); px_.assign(size_t(w_) * h_, fill); }
    int w() const { return w_; }
    int h() const { return h_; }
    bool empty() const { return w_ == 0 || h_ == 0; }
    uint32_t* data() { return px_.data(); }
    const uint32_t* data() const { return px_.data(); }
    uint32_t* row(int y) { return px_.data() + size_t(y) * w_; }
    const uint32_t* row(int y) const { return px_.data() + size_t(y) * w_; }
    uint32_t get(int x, int y) const { return (x < 0 || y < 0 || x >= w_ || y >= h_) ? 0 : px_[size_t(y) * w_ + x]; }
    void set(int x, int y, uint32_t p) { if (x >= 0 && y >= 0 && x < w_ && y < h_) px_[size_t(y) * w_ + x] = p; }
    void fill(uint32_t p) { std::fill(px_.begin(), px_.end(), p); }
    Rect bounds() const { return {0, 0, w_, h_}; }
    size_t bytes() const { return px_.size() * 4; }
    // Bilinear sample at normalized coords with wrap or clamp. Returns premultiplied.
    uint32_t sample(float u, float v, bool wrap = true) const;
    uint32_t sample_nearest(float u, float v, bool wrap = true) const;
    Image scaled(int nw, int nh) const;   // area-averaged downscale / bilinear upscale
    Image crop(Rect r) const;
    void blur(int radius);                // separable box blur x3 ~ Gaussian
    void tint(float mul);                 // multiply RGB (premultiplied-safe)
    void desaturate(float amount);
    void flip_vertical();
    std::vector<uint8_t> rgba_straight() const;
    static Image from_rgba_straight(int w, int h, const uint8_t* rgba);
private:
    int w_ = 0, h_ = 0;
    std::vector<uint32_t> px_;
};

// File formats. PNG via libpng; PPM (P3/P6), BMP (24/32-bit uncompressed), TGA (uncompressed) built in.
bool load_image(const std::string& path, Image& out, std::string* err = nullptr);
bool save_png(const std::string& path, const Image& img, std::string* err = nullptr);
bool save_bmp(const std::string& path, const Image& img, std::string* err = nullptr);
bool save_ppm(const std::string& path, const Image& img, std::string* err = nullptr);
bool encode_png(const Image& img, std::string& out);

}  // namespace dge
