// Networking: interfaces, DNS, TCP probe, HTTP(S) client.
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <openssl/err.h>
#include <openssl/ssl.h>

#include "core.hpp"
#include "sys.hpp"

namespace dos {

static uint64_t read_u64(const std::string& p) {
    std::ifstream f(p);
    uint64_t v = 0;
    f >> v;
    return v;
}

std::vector<NetIf> interfaces() {
    std::vector<NetIf> out;
    ifaddrs* ifa = nullptr;
    if (getifaddrs(&ifa) != 0) return out;
    for (auto* i = ifa; i; i = i->ifa_next) {
        if (!i->ifa_addr) continue;
        int fam = i->ifa_addr->sa_family;
        if (fam != AF_INET && fam != AF_INET6) continue;
        NetIf n;
        n.name = i->ifa_name;
        n.family = fam == AF_INET ? "IPv4" : "IPv6";
        char buf[INET6_ADDRSTRLEN] = {0};
        const void* a = fam == AF_INET ? (void*)&((sockaddr_in*)i->ifa_addr)->sin_addr : (void*)&((sockaddr_in6*)i->ifa_addr)->sin6_addr;
        inet_ntop(fam, a, buf, sizeof buf);
        n.address = buf;
        if (i->ifa_netmask) {
            const void* m = fam == AF_INET ? (void*)&((sockaddr_in*)i->ifa_netmask)->sin_addr : (void*)&((sockaddr_in6*)i->ifa_netmask)->sin6_addr;
            inet_ntop(fam, m, buf, sizeof buf);
            n.netmask = buf;
        }
        n.up = i->ifa_flags & IFF_UP;
        n.loopback = i->ifa_flags & IFF_LOOPBACK;
        n.rx = read_u64("/sys/class/net/" + n.name + "/statistics/rx_bytes");
        n.tx = read_u64("/sys/class/net/" + n.name + "/statistics/tx_bytes");
        out.push_back(n);
    }
    freeifaddrs(ifa);
    return out;
}

std::vector<std::string> dns_servers() {
    std::vector<std::string> v;
    std::ifstream f("/etc/resolv.conf");
    std::string line;
    while (std::getline(f, line)) {
        line = trim(line);
        if (line.rfind("nameserver", 0) == 0) v.push_back(trim(line.substr(10)));
    }
    return v;
}

std::string default_gateway() {
    std::ifstream f("/proc/net/route");
    std::string line;
    std::getline(f, line);
    while (std::getline(f, line)) {
        char iface[32];
        unsigned dest, gw;
        if (sscanf(line.c_str(), "%31s %x %x", iface, &dest, &gw) == 3 && dest == 0) {
            in_addr a{gw};
            return std::string(inet_ntoa(a)) + " (" + iface + ")";
        }
    }
    return "";
}

std::vector<std::string> resolve_host(const std::string& name, std::string* err) {
    Json h = Registry::get().value("Network\\Hosts\\" + lower(name));
    if (h.is_string()) return {h.as_str()};
    addrinfo hints{}, *res = nullptr;
    hints.ai_socktype = SOCK_STREAM;
    int rc = getaddrinfo(name.c_str(), nullptr, &hints, &res);
    if (rc != 0) { if (err) *err = gai_strerror(rc); return {}; }
    std::vector<std::string> v;
    for (auto* r = res; r; r = r->ai_next) {
        char buf[INET6_ADDRSTRLEN];
        const void* a = r->ai_family == AF_INET ? (void*)&((sockaddr_in*)r->ai_addr)->sin_addr : (void*)&((sockaddr_in6*)r->ai_addr)->sin6_addr;
        inet_ntop(r->ai_family, a, buf, sizeof buf);
        if (std::find(v.begin(), v.end(), buf) == v.end()) v.push_back(buf);
    }
    freeaddrinfo(res);
    return v;
}

static int tcp_connect(const std::string& host, int port, int timeout_ms, std::string* err) {
    addrinfo hints{}, *res = nullptr;
    hints.ai_socktype = SOCK_STREAM;
    std::string target = host;
    Json h = Registry::get().value("Network\\Hosts\\" + lower(host));
    if (h.is_string()) target = h.as_str();
    int rc = getaddrinfo(target.c_str(), std::to_string(port).c_str(), &hints, &res);
    if (rc != 0) { if (err) *err = gai_strerror(rc); return -1; }
    int fd = -1;
    for (auto* r = res; r; r = r->ai_next) {
        fd = socket(r->ai_family, r->ai_socktype, r->ai_protocol);
        if (fd < 0) continue;
        fcntl(fd, F_SETFL, O_NONBLOCK);
        if (connect(fd, r->ai_addr, r->ai_addrlen) == 0) break;
        if (errno == EINPROGRESS) {
            pollfd p{fd, POLLOUT, 0};
            if (poll(&p, 1, timeout_ms) == 1) {
                int e = 0;
                socklen_t l = sizeof e;
                getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &l);
                if (e == 0) break;
                if (err) *err = std::strerror(e);
            } else if (err) *err = "timed out";
        } else if (err) *err = std::strerror(errno);
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    if (fd >= 0) fcntl(fd, F_SETFL, 0);
    return fd;
}

double tcp_probe(const std::string& host, int port, int timeout_ms, std::string* err) {
    double t0 = now_s();
    int fd = tcp_connect(host, port, timeout_ms, err);
    if (fd < 0) return -1;
    close(fd);
    return (now_s() - t0) * 1000.0;
}

Url parse_url(const std::string& u) {
    Url r;
    auto p = u.find("://");
    if (p == std::string::npos) return r;
    r.scheme = lower(u.substr(0, p));
    std::string rest = u.substr(p + 3);
    auto s = rest.find('/');
    std::string hp = s == std::string::npos ? rest : rest.substr(0, s);
    r.path = s == std::string::npos ? "/" : rest.substr(s);
    auto c = hp.rfind(':');
    if (c != std::string::npos && hp.find(']') == std::string::npos) {
        r.host = hp.substr(0, c);
        r.port = std::atoi(hp.c_str() + c + 1);
    } else r.host = hp;
    if (!r.port) r.port = r.scheme == "https" ? 443 : 80;
    r.ok = (r.scheme == "http" || r.scheme == "https") && !r.host.empty();
    return r;
}

std::string HttpResponse::header(const std::string& name) const {
    for (auto& [k, v] : headers) if (lower(k) == lower(name)) return v;
    return "";
}

namespace {
struct Conn {
    int fd = -1;
    SSL_CTX* ctx = nullptr;
    SSL* ssl = nullptr;
    ~Conn() {
        if (ssl) { SSL_shutdown(ssl); SSL_free(ssl); }
        if (ctx) SSL_CTX_free(ctx);
        if (fd >= 0) close(fd);
    }
    bool write_all(const std::string& d) {
        size_t off = 0;
        while (off < d.size()) {
            long n = ssl ? SSL_write(ssl, d.data() + off, int(d.size() - off)) : ::send(fd, d.data() + off, d.size() - off, MSG_NOSIGNAL);
            if (n <= 0) return false;
            off += size_t(n);
        }
        return true;
    }
    long read_some(char* b, size_t n) { return ssl ? SSL_read(ssl, b, int(n)) : ::recv(fd, b, n, 0); }
};
std::string ssl_err() {
    unsigned long e = ERR_get_error();
    char b[256];
    ERR_error_string_n(e, b, sizeof b);
    return e ? b : "TLS error";
}
}  // namespace

static std::string dechunk(const std::string& in) {
    std::string out;
    size_t i = 0;
    while (i < in.size()) {
        size_t e = in.find("\r\n", i);
        if (e == std::string::npos) break;
        size_t n = std::strtoul(in.substr(i, e - i).c_str(), nullptr, 16);
        if (n == 0) break;
        out += in.substr(e + 2, n);
        i = e + 2 + n + 2;
    }
    return out;
}

HttpResponse http_request(const std::string& method, const std::string& url_in, const std::string& body,
                          const std::vector<std::pair<std::string, std::string>>& hdrs,
                          std::function<void(int64_t, int64_t)> progress, int timeout_ms) {
    HttpResponse resp;
    std::string url = url_in;
    double t0 = now_s();
    for (int hop = 0; hop < 6; hop++) {
        resp = HttpResponse{};
        Url u = parse_url(url);
        if (!u.ok) { resp.error = "Unsupported or malformed URL (http:// and https:// only)"; return resp; }
        Conn c;
        c.fd = tcp_connect(u.host, u.port, timeout_ms, &resp.error);
        if (c.fd < 0) { resp.error = "Connect to " + u.host + " failed: " + resp.error; return resp; }
        timeval tv{timeout_ms / 1000, (timeout_ms % 1000) * 1000};
        setsockopt(c.fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        if (u.scheme == "https") {
            c.ctx = SSL_CTX_new(TLS_client_method());
            SSL_CTX_set_default_verify_paths(c.ctx);
            SSL_CTX_set_verify(c.ctx, SSL_VERIFY_PEER, nullptr);
            c.ssl = SSL_new(c.ctx);
            SSL_set_tlsext_host_name(c.ssl, u.host.c_str());
            SSL_set1_host(c.ssl, u.host.c_str());
            SSL_set_fd(c.ssl, c.fd);
            if (SSL_connect(c.ssl) != 1) { resp.error = "TLS handshake failed: " + ssl_err(); return resp; }
        }
        std::string req = method + " " + u.path + " HTTP/1.1\r\nHost: " + u.host + "\r\n"
                          "User-Agent: DOS-ModernEdition/1.0 (FreeCAS++)\r\nAccept: */*\r\nConnection: close\r\n";
        for (auto& [k, v] : hdrs) req += k + ": " + v + "\r\n";
        if (!body.empty() || method == "POST") req += "Content-Length: " + std::to_string(body.size()) + "\r\n";
        req += "\r\n" + body;
        if (!c.write_all(req)) { resp.error = "Send failed"; return resp; }
        std::string raw;
        char buf[16384];
        int64_t total = -1;
        size_t hdr_end = std::string::npos;
        while (true) {
            long n = c.read_some(buf, sizeof buf);
            if (n <= 0) break;
            raw.append(buf, size_t(n));
            if (raw.size() > 64u * 1024 * 1024) { resp.error = "Response larger than 64 MB limit"; return resp; }
            if (hdr_end == std::string::npos) {
                hdr_end = raw.find("\r\n\r\n");
                if (hdr_end != std::string::npos) {
                    auto p = lower(raw.substr(0, hdr_end)).find("content-length:");
                    if (p != std::string::npos) total = std::atoll(raw.c_str() + p + 15);
                }
            }
            if (progress && hdr_end != std::string::npos) progress(int64_t(raw.size() - hdr_end - 4), total);
        }
        if (hdr_end == std::string::npos) { resp.error = raw.empty() ? "No response (timeout or connection closed)" : "Malformed response"; return resp; }
        auto lines = split(raw.substr(0, hdr_end), '\n');
        std::string sl = trim(lines[0]);
        auto sp = sl.find(' ');
        resp.status = sp == std::string::npos ? 0 : std::atoi(sl.c_str() + sp + 1);
        auto sp2 = sl.find(' ', sp + 1);
        resp.status_text = sp2 == std::string::npos ? "" : sl.substr(sp2 + 1);
        for (size_t i = 1; i < lines.size(); i++) {
            auto cpos = lines[i].find(':');
            if (cpos != std::string::npos) resp.headers.push_back({trim(lines[i].substr(0, cpos)), trim(lines[i].substr(cpos + 1))});
        }
        resp.body = raw.substr(hdr_end + 4);
        if (lower(resp.header("Transfer-Encoding")).find("chunked") != std::string::npos) resp.body = dechunk(resp.body);
        resp.final_url = url;
        std::string loc = resp.header("Location");
        if (resp.status >= 300 && resp.status < 400 && !loc.empty()) {
            if (loc[0] == '/') loc = u.scheme + "://" + u.host + (u.port == 80 || u.port == 443 ? "" : ":" + std::to_string(u.port)) + loc;
            url = loc;
            continue;
        }
        break;
    }
    resp.ms = (now_s() - t0) * 1000;
    return resp;
}

}  // namespace dos
