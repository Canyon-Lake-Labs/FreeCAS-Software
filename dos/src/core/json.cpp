#include "json.hpp"

#include <cmath>
#include <cstdio>

namespace dos {

std::string Json::as_str(const std::string& d) const {
    if (t_ == Type::String) return s_;
    if (t_ == Type::Number) {
        char buf[64];
        if (std::floor(n_) == n_ && std::fabs(n_) < 1e15) std::snprintf(buf, sizeof buf, "%lld", (long long)n_);
        else std::snprintf(buf, sizeof buf, "%.17g", n_);
        return buf;
    }
    if (t_ == Type::Bool) return b_ ? "true" : "false";
    return d;
}

bool Json::operator==(const Json& o) const {
    if (t_ != o.t_) return false;
    switch (t_) {
        case Type::Null: return true;
        case Type::Bool: return b_ == o.b_;
        case Type::Number: return n_ == o.n_;
        case Type::String: return s_ == o.s_;
        case Type::Array: return *a_ == *o.a_;
        case Type::Object: return *o_ == *o.o_;
    }
    return false;
}

static void esc(std::string& out, const std::string& s) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            default:
                if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); out += b; }
                else out += char(c);
        }
    }
    out += '"';
}

void Json::dump_to(std::string& out, int indent, int depth) const {
    auto nl = [&](int d) { if (indent >= 0) { out += '\n'; out.append(size_t(indent * d), ' '); } };
    switch (t_) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += b_ ? "true" : "false"; break;
        case Type::Number:
            if (std::isfinite(n_)) out += as_str(); else out += "null";
            break;
        case Type::String: esc(out, s_); break;
        case Type::Array: {
            if (a_->empty()) { out += "[]"; break; }
            out += '[';
            bool first = true;
            for (auto& v : *a_) {
                if (!first) out += indent >= 0 ? "," : ", ";
                first = false; nl(depth + 1); v.dump_to(out, indent, depth + 1);
            }
            nl(depth); out += ']';
            break;
        }
        case Type::Object: {
            if (o_->empty()) { out += "{}"; break; }
            out += '{';
            bool first = true;
            for (auto& [k, v] : *o_) {
                if (!first) out += indent >= 0 ? "," : ", ";
                first = false; nl(depth + 1); esc(out, k); out += ": "; v.dump_to(out, indent, depth + 1);
            }
            nl(depth); out += '}';
            break;
        }
    }
}

std::string Json::dump(int indent) const { std::string s; dump_to(s, indent, 0); return s; }

namespace {
struct Parser {
    const std::string& s;
    size_t i = 0;
    [[noreturn]] void fail(const char* m) { throw std::runtime_error(std::string("JSON: ") + m + " at " + std::to_string(i)); }
    void ws() { while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) i++; }
    bool lit(const char* w) {
        size_t n = std::char_traits<char>::length(w);
        if (s.compare(i, n, w) == 0) { i += n; return true; }
        return false;
    }
    static void utf8(std::string& o, uint32_t cp) {
        if (cp < 0x80) o += char(cp);
        else if (cp < 0x800) { o += char(0xC0 | (cp >> 6)); o += char(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { o += char(0xE0 | (cp >> 12)); o += char(0x80 | ((cp >> 6) & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
        else { o += char(0xF0 | (cp >> 18)); o += char(0x80 | ((cp >> 12) & 0x3F)); o += char(0x80 | ((cp >> 6) & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
    }
    uint32_t hex4() {
        if (i + 4 > s.size()) fail("bad \\u escape");
        uint32_t v = 0;
        for (int k = 0; k < 4; k++) {
            char c = s[i++]; v <<= 4;
            if (c >= '0' && c <= '9') v |= c - '0';
            else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10;
            else fail("bad hex");
        }
        return v;
    }
    std::string str() {
        if (s[i] != '"') fail("expected string");
        i++;
        std::string o;
        while (true) {
            if (i >= s.size()) fail("unterminated string");
            char c = s[i++];
            if (c == '"') break;
            if (c != '\\') { o += c; continue; }
            if (i >= s.size()) fail("bad escape");
            char e = s[i++];
            switch (e) {
                case '"': o += '"'; break; case '\\': o += '\\'; break; case '/': o += '/'; break;
                case 'n': o += '\n'; break; case 'r': o += '\r'; break; case 't': o += '\t'; break;
                case 'b': o += '\b'; break; case 'f': o += '\f'; break;
                case 'u': {
                    uint32_t cp = hex4();
                    if (cp >= 0xD800 && cp < 0xDC00 && i + 1 < s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                        i += 2; uint32_t lo = hex4();
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    }
                    utf8(o, cp); break;
                }
                default: fail("bad escape");
            }
        }
        return o;
    }
    Json val(int depth) {
        if (depth > 200) fail("nesting too deep");
        ws();
        if (i >= s.size()) fail("unexpected end");
        char c = s[i];
        if (c == '{') {
            i++; Json o = Json::object(); ws();
            if (i < s.size() && s[i] == '}') { i++; return o; }
            while (true) {
                ws(); std::string k = str(); ws();
                if (i >= s.size() || s[i] != ':') fail("expected ':'");
                i++; o[k] = val(depth + 1); ws();
                if (i < s.size() && s[i] == ',') { i++; continue; }
                if (i < s.size() && s[i] == '}') { i++; return o; }
                fail("expected ',' or '}'");
            }
        }
        if (c == '[') {
            i++; Json a = Json::array(); ws();
            if (i < s.size() && s[i] == ']') { i++; return a; }
            while (true) {
                a.push(val(depth + 1)); ws();
                if (i < s.size() && s[i] == ',') { i++; continue; }
                if (i < s.size() && s[i] == ']') { i++; return a; }
                fail("expected ',' or ']'");
            }
        }
        if (c == '"') return Json(str());
        if (lit("true")) return Json(true);
        if (lit("false")) return Json(false);
        if (lit("null")) return Json();
        if (c == '-' || (c >= '0' && c <= '9')) {
            size_t st = i;
            if (s[i] == '-') i++;
            while (i < s.size() && (isdigit((unsigned char)s[i]) || s[i] == '.' || s[i] == 'e' || s[i] == 'E' || s[i] == '+' || s[i] == '-')) i++;
            try { return Json(std::stod(s.substr(st, i - st))); } catch (...) { fail("bad number"); }
        }
        fail("unexpected character");
    }
};
}  // namespace

Json Json::parse(const std::string& text) {
    Parser p{text};
    Json v = p.val(0);
    p.ws();
    if (p.i != text.size()) p.fail("trailing data");
    return v;
}

}  // namespace dos
