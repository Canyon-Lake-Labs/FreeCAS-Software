// Host-facing system layer: /proc system info, host processes, networking, HTTP, crypto.
// Everything here reports real data from the host/container; nothing is simulated.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace dos {

// ---- System information (/proc, uname, statvfs) ---------------------------------------------
struct CpuInfo { std::string model; int cores = 0; double mhz = 0; };
struct MemInfo { uint64_t total = 0, available = 0, swap_total = 0, swap_free = 0; };
struct DiskInfo { std::string drive, host_path; uint64_t total = 0, free = 0; };
struct HostProc { int pid; std::string name, state; uint64_t rss_kb; double cpu_s; int threads; };
CpuInfo cpu_info();
MemInfo mem_info();
std::vector<DiskInfo> disk_info();
std::string kernel_version();
std::string hostname();
double uptime_s();
double load_avg1();
// Overall CPU busy fraction since the previous call (0..1), from /proc/stat.
double cpu_usage();
std::vector<HostProc> host_processes();
bool host_kill(int pid, std::string* err);  // SIGTERM, only processes we are allowed to signal
// GPU/display info: what we can actually see from inside the container.
std::vector<std::string> display_info();

// ---- Networking ---------------------------------------------------------------------------
struct NetIf { std::string name, family, address, netmask; bool up = false, loopback = false; uint64_t rx = 0, tx = 0; };
std::vector<NetIf> interfaces();
std::vector<std::string> dns_servers();
std::string default_gateway();
// Resolves via getaddrinfo, after checking the registry Network\Hosts table (like NETSVC).
std::vector<std::string> resolve_host(const std::string& name, std::string* err = nullptr);
// TCP connect probe (ICMP needs CAP_NET_RAW, which the container drops). Returns ms or -1.
double tcp_probe(const std::string& host, int port, int timeout_ms, std::string* err = nullptr);

struct HttpResponse {
    int status = 0;
    std::string status_text, body, error, final_url;
    std::vector<std::pair<std::string, std::string>> headers;
    double ms = 0;
    std::string header(const std::string& name) const;
};
// HTTP/1.1 GET/POST over plain TCP or TLS (OpenSSL, certificate verification on).
// Follows up to 5 redirects. progress(bytes_so_far, total_or_-1) may be called from the caller's thread.
HttpResponse http_request(const std::string& method, const std::string& url, const std::string& body = "",
                          const std::vector<std::pair<std::string, std::string>>& headers = {},
                          std::function<void(int64_t, int64_t)> progress = nullptr, int timeout_ms = 15000);
struct Url { std::string scheme, host, path; int port = 0; bool ok = false; };
Url parse_url(const std::string& u);

// ---- Crypto (OpenSSL) ---------------------------------------------------------------------
std::string random_bytes(size_t n);
std::string to_hex(const std::string& bin);
std::string from_hex(const std::string& hex);
std::string base64(const std::string& bin);
std::string unbase64(const std::string& b64);
std::string digest(const std::string& algo, const std::string& data);  // "md5","sha1","sha256","sha512"
std::string file_digest(const std::string& algo, const std::string& host_path, std::string* err = nullptr);
uint32_t crc32_of(const std::string& data);
// scrypt (N=2^15, r=8, p=1) derived key.
std::string kdf_scrypt(const std::string& pw, const std::string& salt, size_t len = 32);
// "scrypt$<salt hex>$<hash hex>" password hashing for user accounts.
std::string password_hash(const std::string& pw);
bool password_verify(const std::string& pw, const std::string& stored);
// AES-256-GCM. seal() output = 12-byte nonce || ciphertext || 16-byte tag.
std::string aes_gcm_seal(const std::string& key, const std::string& plain, const std::string& aad = "");
bool aes_gcm_open(const std::string& key, const std::string& sealed, std::string& plain, const std::string& aad = "");

}  // namespace dos
