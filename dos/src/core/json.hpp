// Minimal JSON value + parser/serializer. Enough for REGISTRY.FCR, layout files and settings.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace dos {

class Json {
public:
    using Object = std::map<std::string, Json>;
    using Array = std::vector<Json>;
    enum class Type { Null, Bool, Number, String, Array, Object };

    Json() = default;
    Json(std::nullptr_t) {}
    Json(bool b) : t_(Type::Bool), b_(b) {}
    Json(int n) : t_(Type::Number), n_(n) {}
    Json(int64_t n) : t_(Type::Number), n_(double(n)) {}
    Json(double n) : t_(Type::Number), n_(n) {}
    Json(const char* s) : t_(Type::String), s_(s) {}
    Json(std::string s) : t_(Type::String), s_(std::move(s)) {}
    Json(Array a) : t_(Type::Array), a_(std::make_shared<Array>(std::move(a))) {}
    Json(Object o) : t_(Type::Object), o_(std::make_shared<Object>(std::move(o))) {}
    Json(const Json& o) { *this = o; }
    Json& operator=(const Json& o) {
        t_ = o.t_; b_ = o.b_; n_ = o.n_; s_ = o.s_;
        a_ = o.a_ ? std::make_shared<Array>(*o.a_) : nullptr;
        o_ = o.o_ ? std::make_shared<Object>(*o.o_) : nullptr;
        return *this;
    }
    Json(Json&&) = default;
    Json& operator=(Json&&) = default;

    static Json object() { return Json(Object{}); }
    static Json array() { return Json(Array{}); }

    Type type() const { return t_; }
    bool is_null() const { return t_ == Type::Null; }
    bool is_object() const { return t_ == Type::Object; }
    bool is_array() const { return t_ == Type::Array; }
    bool is_string() const { return t_ == Type::String; }
    bool is_number() const { return t_ == Type::Number; }
    bool is_bool() const { return t_ == Type::Bool; }

    bool as_bool(bool d = false) const { return t_ == Type::Bool ? b_ : (t_ == Type::Number ? n_ != 0 : d); }
    double as_num(double d = 0) const { return t_ == Type::Number ? n_ : d; }
    int as_int(int d = 0) const { return t_ == Type::Number ? int(n_) : d; }
    std::string as_str(const std::string& d = "") const;

    Object& obj() { if (t_ != Type::Object) { t_ = Type::Object; o_ = std::make_shared<Object>(); } return *o_; }
    const Object& obj() const { static const Object e; return t_ == Type::Object ? *o_ : e; }
    Array& arr() { if (t_ != Type::Array) { t_ = Type::Array; a_ = std::make_shared<Array>(); } return *a_; }
    const Array& arr() const { static const Array e; return t_ == Type::Array ? *a_ : e; }

    Json& operator[](const std::string& k) { return obj()[k]; }
    const Json& operator[](const std::string& k) const {
        static const Json nul; if (t_ != Type::Object) return nul;
        auto it = o_->find(k); return it == o_->end() ? nul : it->second;
    }
    bool has(const std::string& k) const { return t_ == Type::Object && o_->count(k); }
    void push(Json v) { arr().push_back(std::move(v)); }
    size_t size() const { return t_ == Type::Array ? a_->size() : t_ == Type::Object ? o_->size() : 0; }

    bool operator==(const Json& o) const;
    bool operator!=(const Json& o) const { return !(*this == o); }

    // indent < 0: compact. indent >= 0 matches Python json.dumps(indent=N).
    std::string dump(int indent = -1) const;
    static Json parse(const std::string& text);  // throws std::runtime_error

private:
    void dump_to(std::string& out, int indent, int depth) const;
    Type t_ = Type::Null;
    bool b_ = false;
    double n_ = 0;
    std::string s_;
    std::shared_ptr<Array> a_;
    std::shared_ptr<Object> o_;
};

}  // namespace dos
