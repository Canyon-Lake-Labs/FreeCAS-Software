// Crypto primitives over OpenSSL 3 (hashes, scrypt, AES-256-GCM) and zlib (CRC-32).
#include <fstream>
#include <memory>
#include <stdexcept>

#include <openssl/evp.h>
#include <openssl/rand.h>
#include <zlib.h>

#include "sys.hpp"

namespace dos {

std::string random_bytes(size_t n) {
    std::string s(n, '\0');
    if (RAND_bytes(reinterpret_cast<unsigned char*>(&s[0]), int(n)) != 1) throw std::runtime_error("RAND_bytes failed");
    return s;
}

std::string to_hex(const std::string& bin) {
    static const char* h = "0123456789abcdef";
    std::string o;
    o.reserve(bin.size() * 2);
    for (unsigned char c : bin) { o += h[c >> 4]; o += h[c & 15]; }
    return o;
}

std::string from_hex(const std::string& hex) {
    auto v = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string o;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) {
        int a = v(hex[i]), b = v(hex[i + 1]);
        if (a < 0 || b < 0) return "";
        o += char(a * 16 + b);
    }
    return o;
}

std::string base64(const std::string& bin) {
    std::string o(4 * ((bin.size() + 2) / 3) + 1, '\0');
    int n = EVP_EncodeBlock(reinterpret_cast<unsigned char*>(&o[0]), reinterpret_cast<const unsigned char*>(bin.data()), int(bin.size()));
    o.resize(size_t(n));
    return o;
}

std::string unbase64(const std::string& b64) {
    if (b64.empty()) return "";
    std::string o(3 * b64.size() / 4 + 3, '\0');
    int n = EVP_DecodeBlock(reinterpret_cast<unsigned char*>(&o[0]), reinterpret_cast<const unsigned char*>(b64.data()), int(b64.size()));
    if (n < 0) return "";
    size_t pad = 0;
    if (b64.size() >= 1 && b64.back() == '=') pad++;
    if (b64.size() >= 2 && b64[b64.size() - 2] == '=') pad++;
    o.resize(size_t(n) - pad);
    return o;
}

static const EVP_MD* md_for(const std::string& algo) {
    if (algo == "md5") return EVP_md5();
    if (algo == "sha1") return EVP_sha1();
    if (algo == "sha256") return EVP_sha256();
    if (algo == "sha512") return EVP_sha512();
    return nullptr;
}

std::string digest(const std::string& algo, const std::string& data) {
    const EVP_MD* md = md_for(algo);
    if (!md) return "";
    unsigned char out[EVP_MAX_MD_SIZE];
    unsigned len = 0;
    EVP_Digest(data.data(), data.size(), out, &len, md, nullptr);
    return std::string(reinterpret_cast<char*>(out), len);
}

std::string file_digest(const std::string& algo, const std::string& path, std::string* err) {
    const EVP_MD* md = md_for(algo);
    if (!md) { if (err) *err = "unknown algorithm " + algo; return ""; }
    std::ifstream f(path, std::ios::binary);
    if (!f) { if (err) *err = "cannot open file"; return ""; }
    std::unique_ptr<EVP_MD_CTX, void (*)(EVP_MD_CTX*)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    EVP_DigestInit_ex(ctx.get(), md, nullptr);
    char buf[65536];
    while (f.read(buf, sizeof buf) || f.gcount() > 0) EVP_DigestUpdate(ctx.get(), buf, size_t(f.gcount()));
    unsigned char out[EVP_MAX_MD_SIZE];
    unsigned len = 0;
    EVP_DigestFinal_ex(ctx.get(), out, &len);
    return std::string(reinterpret_cast<char*>(out), len);
}

uint32_t crc32_of(const std::string& data) {
    return uint32_t(crc32(0L, reinterpret_cast<const Bytef*>(data.data()), uInt(data.size())));
}

std::string kdf_scrypt(const std::string& pw, const std::string& salt, size_t len) {
    std::string out(len, '\0');
    if (EVP_PBE_scrypt(pw.data(), pw.size(), reinterpret_cast<const unsigned char*>(salt.data()), salt.size(),
                       1u << 15, 8, 1, 64u * 1024 * 1024, reinterpret_cast<unsigned char*>(&out[0]), len) != 1)
        throw std::runtime_error("scrypt failed");
    return out;
}

std::string password_hash(const std::string& pw) {
    std::string salt = random_bytes(16);
    return "scrypt$" + to_hex(salt) + "$" + to_hex(kdf_scrypt(pw, salt));
}

bool password_verify(const std::string& pw, const std::string& stored) {
    auto a = stored.find('$'), b = stored.rfind('$');
    if (a == std::string::npos || a == b || stored.substr(0, a) != "scrypt") return false;
    std::string salt = from_hex(stored.substr(a + 1, b - a - 1));
    std::string want = from_hex(stored.substr(b + 1));
    std::string got = kdf_scrypt(pw, salt, want.size());
    // constant-time compare
    unsigned char d = got.size() != want.size();
    for (size_t i = 0; i < want.size() && i < got.size(); i++) d |= (unsigned char)(got[i] ^ want[i]);
    return d == 0;
}

std::string aes_gcm_seal(const std::string& key, const std::string& plain, const std::string& aad) {
    if (key.size() != 32) throw std::runtime_error("AES-256-GCM needs a 32-byte key");
    std::string nonce = random_bytes(12);
    std::unique_ptr<EVP_CIPHER_CTX, void (*)(EVP_CIPHER_CTX*)> c(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    auto K = reinterpret_cast<const unsigned char*>(key.data());
    auto N = reinterpret_cast<const unsigned char*>(nonce.data());
    EVP_EncryptInit_ex(c.get(), EVP_aes_256_gcm(), nullptr, K, N);
    int n = 0;
    if (!aad.empty()) EVP_EncryptUpdate(c.get(), nullptr, &n, reinterpret_cast<const unsigned char*>(aad.data()), int(aad.size()));
    std::string ct(plain.size() + 16, '\0');
    auto O = reinterpret_cast<unsigned char*>(&ct[0]);
    EVP_EncryptUpdate(c.get(), O, &n, reinterpret_cast<const unsigned char*>(plain.data()), int(plain.size()));
    int total = n;
    EVP_EncryptFinal_ex(c.get(), O + total, &n);
    total += n;
    ct.resize(size_t(total));
    unsigned char tag[16];
    EVP_CIPHER_CTX_ctrl(c.get(), EVP_CTRL_GCM_GET_TAG, 16, tag);
    return nonce + ct + std::string(reinterpret_cast<char*>(tag), 16);
}

bool aes_gcm_open(const std::string& key, const std::string& sealed, std::string& plain, const std::string& aad) {
    if (key.size() != 32 || sealed.size() < 28) return false;
    std::string nonce = sealed.substr(0, 12), tag = sealed.substr(sealed.size() - 16);
    std::string ct = sealed.substr(12, sealed.size() - 28);
    std::unique_ptr<EVP_CIPHER_CTX, void (*)(EVP_CIPHER_CTX*)> c(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    EVP_DecryptInit_ex(c.get(), EVP_aes_256_gcm(), nullptr, reinterpret_cast<const unsigned char*>(key.data()),
                       reinterpret_cast<const unsigned char*>(nonce.data()));
    int n = 0;
    if (!aad.empty()) EVP_DecryptUpdate(c.get(), nullptr, &n, reinterpret_cast<const unsigned char*>(aad.data()), int(aad.size()));
    std::string out(ct.size() + 16, '\0');
    auto O = reinterpret_cast<unsigned char*>(&out[0]);
    EVP_DecryptUpdate(c.get(), O, &n, reinterpret_cast<const unsigned char*>(ct.data()), int(ct.size()));
    int total = n;
    EVP_CIPHER_CTX_ctrl(c.get(), EVP_CTRL_GCM_SET_TAG, 16, const_cast<char*>(tag.data()));
    if (EVP_DecryptFinal_ex(c.get(), O + total, &n) != 1) return false;
    total += n;
    out.resize(size_t(total));
    plain = out;
    return true;
}

}  // namespace dos
