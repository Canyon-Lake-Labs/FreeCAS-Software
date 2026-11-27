// Wavefront OBJ + MTL loader. Supports v/vt/vn, f with any of v, v/vt, v//vn, v/vt/vn (negative
// indices allowed), polygons (fan-triangulated), usemtl/mtllib, and MTL Kd/Ks/Ke/Ns/d/Tr/map_Kd.
// Ignored: curves, surfaces, smoothing groups, l/p elements, and every other MTL map.
#include <fstream>
#include <map>
#include <sstream>
#include <tuple>

#include "render3d.hpp"

namespace dge {

namespace {

std::string dir_of(const std::string& p) {
    size_t s = p.find_last_of("/\\");
    return s == std::string::npos ? std::string() : p.substr(0, s + 1);
}

std::string rest_of_line(std::istringstream& ss) {
    std::string r;
    std::getline(ss, r);
    size_t a = r.find_first_not_of(" \t"), b = r.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : r.substr(a, b - a + 1);
}

void load_mtl(const std::string& path, std::vector<Material>& mats, std::map<std::string, int>& by_name) {
    std::ifstream f(path);
    if (!f) return;  // a missing MTL is not fatal: faces fall back to the default material
    std::string line;
    Material* m = nullptr;
    while (std::getline(f, line)) {
        std::istringstream ss(line);
        std::string k;
        if (!(ss >> k) || k[0] == '#') continue;
        if (k == "newmtl") {
            Material nm;
            nm.name = rest_of_line(ss);
            by_name[nm.name] = int(mats.size());
            mats.push_back(nm);
            m = &mats.back();
        } else if (!m) {
            continue;
        } else if (k == "Kd") { ss >> m->kd.x >> m->kd.y >> m->kd.z;
        } else if (k == "Ks") { ss >> m->ks.x >> m->ks.y >> m->ks.z;
        } else if (k == "Ke") { ss >> m->ke.x >> m->ke.y >> m->ke.z;
        } else if (k == "Ns") { ss >> m->shininess; m->shininess = std::clamp(m->shininess, 1.0f, 1000.0f);
        } else if (k == "d") { ss >> m->opacity;
        } else if (k == "Tr") { float t = 0; ss >> t; m->opacity = 1 - t;
        } else if (k == "map_Kd") {
            // Options such as "-s 1 1 1" may precede the file name; the name is the last token.
            std::string tok, name;
            while (ss >> tok) name = tok;
            auto img = std::make_shared<Image>();
            if (!name.empty() && load_image(dir_of(path) + name, *img)) m->texture = img;
        }
    }
}

}  // namespace

bool load_obj(const std::string& path, Mesh& out, std::string* err) {
    std::ifstream f(path);
    if (!f) { if (err) *err = "cannot open " + path; return false; }
    std::vector<Vec3> P, N;
    std::vector<Vec2> T;
    std::vector<Material> mats;
    std::map<std::string, int> by_name;
    std::map<std::tuple<int, int, int>, uint32_t> cache;  // (v, vt, vn) -> vertex index
    std::vector<std::vector<uint32_t>> per_mat(1);       // triangle lists, slot 0 = default material
    int cur = 0;
    bool missing_normals = false;
    Mesh m;
    m.name = path.substr(path.find_last_of("/\\") + 1);
    std::string line;
    int lineno = 0;

    auto fix = [](int i, size_t n) { return i < 0 ? int(n) + i : i - 1; };  // OBJ is 1-based, negative = relative
    while (std::getline(f, line)) {
        lineno++;
        std::istringstream ss(line);
        std::string k;
        if (!(ss >> k) || k[0] == '#') continue;
        if (k == "v") { Vec3 p; ss >> p.x >> p.y >> p.z; P.push_back(p);
        } else if (k == "vt") { Vec2 t; ss >> t.x >> t.y; T.push_back({t.x, 1 - t.y});  // OBJ v=0 is the bottom row
        } else if (k == "vn") { Vec3 n; ss >> n.x >> n.y >> n.z; N.push_back(n.norm());
        } else if (k == "mtllib") { load_mtl(dir_of(path) + rest_of_line(ss), mats, by_name);
        } else if (k == "usemtl") {
            auto it = by_name.find(rest_of_line(ss));
            cur = it == by_name.end() ? 0 : it->second + 1;
            if (per_mat.size() <= size_t(cur)) per_mat.resize(size_t(cur) + 1);
        } else if (k == "f") {
            std::vector<uint32_t> poly;
            std::string tok;
            while (ss >> tok) {
                int vi = 0, ti = 0, ni = 0;
                size_t s1 = tok.find('/'), s2 = s1 == std::string::npos ? s1 : tok.find('/', s1 + 1);
                try {
                    vi = std::stoi(tok.substr(0, s1));
                    if (s1 != std::string::npos && s1 + 1 < tok.size() && tok[s1 + 1] != '/') ti = std::stoi(tok.substr(s1 + 1, s2 - s1 - 1));
                    if (s2 != std::string::npos && s2 + 1 < tok.size()) ni = std::stoi(tok.substr(s2 + 1));
                } catch (...) {
                    if (err) *err = "line " + std::to_string(lineno) + ": bad face index '" + tok + "'";
                    return false;
                }
                int v = fix(vi, P.size()), t = ti ? fix(ti, T.size()) : -1, n = ni ? fix(ni, N.size()) : -1;
                if (v < 0 || v >= int(P.size()) || t >= int(T.size()) || n >= int(N.size())) {
                    if (err) *err = "line " + std::to_string(lineno) + ": face index out of range";
                    return false;
                }
                auto key = std::make_tuple(v, t, n);
                auto it = cache.find(key);
                if (it == cache.end()) {
                    Vertex vx{P[size_t(v)], n >= 0 ? N[size_t(n)] : Vec3{0, 0, 0}, t >= 0 ? T[size_t(t)] : Vec2{0, 0}};
                    if (n < 0) missing_normals = true;
                    it = cache.emplace(key, uint32_t(m.verts.size())).first;
                    m.verts.push_back(vx);
                }
                poly.push_back(it->second);
            }
            for (size_t i = 1; i + 1 < poly.size(); i++)
                per_mat[size_t(cur)].insert(per_mat[size_t(cur)].end(), {poly[0], poly[i], poly[i + 1]});
        }
    }
    if (m.verts.empty()) { if (err) *err = "no faces in " + path; return false; }

    // Material slot 0 is the default; MTL materials follow. Each non-empty slot becomes one SubMesh.
    m.materials.push_back(Material());
    for (auto& mt : mats) m.materials.push_back(mt);
    for (size_t i = 0; i < per_mat.size(); i++) {
        if (per_mat[i].empty()) continue;
        m.parts.push_back({uint32_t(m.idx.size()), uint32_t(per_mat[i].size()), int(i)});
        m.idx.insert(m.idx.end(), per_mat[i].begin(), per_mat[i].end());
    }
    if (missing_normals) m.compute_normals();
    m.finalize();
    out = std::move(m);
    return true;
}

}  // namespace dge
