#include <algorithm>
#include <array>
#include <cmath>

#include "gf_internal.h"

namespace n3ds {
namespace gfi {
namespace {

using C4 = std::array<double, 4>;
double sat(double v) { return v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v; }

double combine(uint32_t mode, double a, double b, double c) {
  switch (mode & 15) {
    case 1: return sat(a * b);
    case 2: return sat(a + b);
    case 3: return sat(a + b - 0.5);
    case 4: return sat(a * c + b * (1.0 - c));
    case 5: return sat(a - b);
    case 8: return sat(sat(a * b) + c);
    case 9: return sat(sat(a + b) * c);
    default: return sat(a);
  }
}

C4 run(const GfMaterial& mt, const C4 con[6], const C4& vertex, const C4 tex[3], double light = 1.0) {
  const C4 one = {1, 1, 1, 1}, lit = {light, 0, light, 0}, primary = {light, light, light, 1};
  C4 prev = {0, 0, 0, 0}, buf = prev, next = prev;
  for (int i = 0; i < 6; i++) {
    const uint32_t src = mt.tev[i][0], op = mt.tev[i][1], mode = mt.tev[i][2], scale = mt.tev[i][4];
    auto from = [&](uint32_t s) -> const C4& {
      switch (s & 15) {
        case 0: return vertex;
        case 1: return primary;
        case 2: return lit;
        case 3: return tex[0];
        case 4: return tex[1];
        case 5: return tex[2];
        case 13: return buf;
        case 14: return con[i];
        case 15: return prev;
        default: return one;
      }
    };
    C4 out;
    for (int ch = 0; ch < 3; ch++) {
      double v[3];
      for (int j = 0; j < 3; j++) {
        const C4& x = from(src >> (4 * j));
        const uint32_t o = (op >> (4 * j)) & 15;
        const double y = (o & ~1u) == 0 ? x[ch] : (o & ~1u) == 2 ? x[3] : (o & ~1u) == 4 ? x[0] : (o & ~1u) == 8 ? x[1] : x[2];
        v[j] = (o & 1) ? 1.0 - y : y;
      }
      out[ch] = sat(combine(mode, v[0], v[1], v[2]) * (double)(1 << (scale & 3)));
    }
    double v[3];
    for (int j = 0; j < 3; j++) {
      static const int AT[4] = {3, 0, 1, 2};
      const uint32_t o = (op >> (12 + 4 * j)) & 7;
      const double y = from(src >> (16 + 4 * j))[AT[o >> 1]];
      v[j] = (o & 1) ? 1.0 - y : y;
    }
    out[3] = sat(combine(mode >> 16, v[0], v[1], v[2]) * (double)(1 << ((scale >> 16) & 3)));
    prev = out;
    buf = next;
    if (i < 4) {
      if ((mt.tev_buffer >> (8 + i)) & 1) for (int k = 0; k < 3; k++) next[k] = out[k];
      if ((mt.tev_buffer >> (12 + i)) & 1) next[3] = out[3];
    }
  }
  return prev;
}

struct Parts {
  C4 own[6], idle[6], vertex = {0, 0, 0, 0};
  bool differs = false;
  int w = 0, h = 0;
  pbr::Rgba pic[3];
  void texel(size_t i, C4 t[3]) const {
    for (int u = 0; u < 3; u++) for (int k = 0; k < 4; k++) t[u][k] = pic[u].px.empty() ? 1.0 : (double)pic[u].px[i * 4 + k] / 255.0;
  }
};

void constants(const GfMaterial& mt, Parts& p) {
  for (int i = 0; i < 6; i++) {
    const int c = std::min<int>(mt.assign[i], 5);
    for (int k = 0; k < 4; k++) p.own[i][k] = p.idle[i][k] = (double)mt.colors[c][k] / 255.0;
    auto it = mt.idle_colors.find(mt.assign[i]);
    if (it == mt.idle_colors.end()) continue;
    for (int k = 0; k < 4; k++) if (it->second[k] >= 0) { p.idle[i][k] = it->second[k]; p.differs |= p.idle[i][k] != p.own[i][k]; }
  }
}

void pictures(const GfModel& gm, const GfMaterial& mt, const std::map<std::string, pbr::Rgba>& texs, const GfCoord& co, int w, int h, Parts& p) {
  double n = 0;
  for (auto& me : gm.meshes)
    for (auto& s : me.subs) {
      if (s.name != mt.name) continue;
      C4 f = {1, 1, 1, 1};
      for (auto& fx : s.fixed) if (fx.first == "col") for (int k = 0; k < 4; k++) f[k] = fx.second[k];
      const bool each = s.verts.has("col");
      for (int r = 0; r < s.verts.n; r++) {
        if (each) { const Arr& a = s.verts.get("col"); for (int k = 0; k < 4; k++) p.vertex[k] += k < a.cols ? a.at(r, k) : 1.0; }
        else for (int k = 0; k < 4; k++) p.vertex[k] += f[k];
      }
      n += s.verts.n;
    }
  for (double& v : p.vertex) v = n > 0 ? sat(v / n) : 1.0;
  p.w = w;
  p.h = h;
  for (auto& c : mt.coords) {
    if (c.unit < 0 || c.unit > 2) continue;
    auto it = texs.find(c.name);
    if (it == texs.end()) continue;
    p.pic[c.unit] = register_to_colour(it->second, c, co, w, h);
    if (p.pic[c.unit].w != w || p.pic[c.unit].h != h) p.pic[c.unit] = pbr::gx_resize(p.pic[c.unit], w, h);
  }
}

}

std::vector<double> idle_light(const GfModel& gm, const GfMaterial& mt, const std::map<std::string, pbr::Rgba>& texs, const GfCoord& co, int w, int h) {
  if (!mt.has_tev || mt.idle_colors.empty()) return {};
  Parts p;
  constants(mt, p);
  if (!p.differs) return {};
  pictures(gm, mt, texs, co, w, h, p);
  std::vector<double> add((size_t)w * h * 3);
  double seen = 0;
  for (size_t i = 0; i < (size_t)w * h; i++) {
    C4 t[3];
    p.texel(i, t);
    const C4 a = run(mt, p.own, p.vertex, t), b = run(mt, p.idle, p.vertex, t);
    double most = 0;
    for (int k = 0; k < 3; k++) {
      add[i * 3 + k] = (b[k] - a[k]) * 255.0;
      most = std::max(most, std::fabs(add[i * 3 + k]));
    }
    seen += most;
  }
  if (seen / (double)((size_t)w * h) < 4.0) return {};
  return add;
}

GlowLook glow_look(const GfModel& gm, const std::map<std::string, pbr::Rgba>& texs) {
  GlowLook out;
  bool switched = false, unlit = true;
  for (auto& mt : gm.materials) {
    const GfCoord* co = colour_coord(mt);
    auto it = co ? texs.find(co->name) : texs.end();
    if (it == texs.end()) continue;
    if (!mt.has_tev) { unlit = false; continue; }
    const int w = it->second.w, h = it->second.h;
    switched |= !idle_light(gm, mt, texs, *co, w, h).empty();
    Parts p;
    constants(mt, p);
    pictures(gm, mt, texs, *co, w, h, p);
    double light = 0, off = 0, s0[3] = {0, 0, 0}, s1[3] = {0, 0, 0};
    C4 v0 = p.vertex, v1 = p.vertex;
    v0[3] = 0;
    v1[3] = 1;
    const size_t n = (size_t)w * h;
    for (size_t i = 0; i < n; i++) {
      C4 t[3];
      p.texel(i, t);
      const C4 a = run(mt, p.idle, p.vertex, t), d = run(mt, p.idle, p.vertex, t, 0.0), x = run(mt, p.idle, v0, t), y = run(mt, p.idle, v1, t);
      double l = 0, o = 0;
      for (int k = 0; k < 3; k++) {
        l = std::max(l, std::fabs(a[k] - d[k]));
        o = std::max(o, std::fabs(x[k] - (double)it->second.px[i * 4 + k] / 255.0));
        s0[k] += x[k];
        s1[k] += y[k];
      }
      light += l;
      off += o;
    }
    const double dn = (double)n;
    if (light / dn * 255.0 >= 1.0) unlit = false;
    if (mt.idle_colors.empty() || off / dn * 255.0 >= 4.0) continue;
    std::array<double, 3> r;
    double low = 1.0, high = 0.0;
    for (int k = 0; k < 3; k++) {
      r[k] = s0[k] > 0 ? s1[k] / s0[k] : 1.0;
      low = std::min(low, r[k]);
      high = std::max(high, r[k]);
    }
    if (low > 0.95 || high > 1.02) continue;
    for (double& x : r) x = sat(x);
    out.tints[mt.name] = r;
  }
  if (!switched) return GlowLook();
  out.own_light = unlit;
  return out;
}

}
}
