#pragma once

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

struct Interval {
    double lo;
    double hi;
};

struct BoolRange {
    bool may_false;
    bool may_true;

    bool is_true() const { return may_true && !may_false; }
    bool is_false() const { return may_false && !may_true; }
};

inline BoolRange bool_true() { return {false, true}; }
inline BoolRange bool_false() { return {true, false}; }
inline BoolRange bool_maybe() { return {true, true}; }

inline BoolRange bool_and(const BoolRange& a, const BoolRange& b) {
    return {a.may_false || b.may_false, a.may_true && b.may_true};
}

inline BoolRange bool_or(const BoolRange& a, const BoolRange& b) {
    return {a.may_false && b.may_false, a.may_true || b.may_true};
}

inline BoolRange bool_not(const BoolRange& a) {
    return {a.may_true, a.may_false};
}

inline double down(double x) {
    return std::nextafter(x, -std::numeric_limits<double>::infinity());
}

inline double up(double x) {
    return std::nextafter(x, std::numeric_limits<double>::infinity());
}

inline Interval make_interval(double a, double b) {
    double lo = std::min(a, b);
    double hi = std::max(a, b);
    return {down(lo), up(hi)};
}

inline Interval interval_neg(const Interval& a) {
    return {down(-a.hi), up(-a.lo)};
}

inline Interval interval_add(const Interval& a, const Interval& b) {
    return {down(a.lo + b.lo), up(a.hi + b.hi)};
}

inline Interval interval_sub(const Interval& a, const Interval& b) {
    return {down(a.lo - b.hi), up(a.hi - b.lo)};
}

inline Interval interval_mul(const Interval& a, const Interval& b) {
    double p1 = a.lo * b.lo;
    double p2 = a.lo * b.hi;
    double p3 = a.hi * b.lo;
    double p4 = a.hi * b.hi;
    double lo = std::min(std::min(p1, p2), std::min(p3, p4));
    double hi = std::max(std::max(p1, p2), std::max(p3, p4));
    return {down(lo), up(hi)};
}

inline Interval interval_abs(const Interval& a) {
    if (a.lo >= 0) return {down(a.lo), up(a.hi)};
    if (a.hi <= 0) return {down(-a.hi), up(-a.lo)};
    double hi = std::max(-a.lo, a.hi);
    return {0.0, up(hi)};
}

inline Interval interval_sqrt(const Interval& a) {
    double lo = std::max(0.0, a.lo);
    double hi = std::max(0.0, a.hi);
    return {down(std::sqrt(lo)), up(std::sqrt(hi))};
}

inline Interval interval_log(const Interval& a) {
    if (a.hi <= 0.0) {
        return {0.0, 0.0};
    }
    if (a.lo <= 0.0) {
        return {-std::numeric_limits<double>::infinity(), up(std::log(a.hi))};
    }
    return {down(std::log(a.lo)), up(std::log(a.hi))};
}

inline bool interval_contains_zero(const Interval& a) {
    return a.lo <= 0.0 && a.hi >= 0.0;
}

inline Interval interval_div(const Interval& a, const Interval& b) {
    if (interval_contains_zero(b)) {
        return {-std::numeric_limits<double>::infinity(),
                std::numeric_limits<double>::infinity()};
    }
    double p1 = a.lo / b.lo;
    double p2 = a.lo / b.hi;
    double p3 = a.hi / b.lo;
    double p4 = a.hi / b.hi;
    double lo = std::min(std::min(p1, p2), std::min(p3, p4));
    double hi = std::max(std::max(p1, p2), std::max(p3, p4));
    return {down(lo), up(hi)};
}

inline Interval interval_min(const Interval& a, const Interval& b) {
    return {down(std::min(a.lo, b.lo)), up(std::min(a.hi, b.hi))};
}

inline Interval interval_max(const Interval& a, const Interval& b) {
    return {down(std::max(a.lo, b.lo)), up(std::max(a.hi, b.hi))};
}

inline bool interval_overlaps(const Interval& a, const Interval& b) {
    return !(a.hi < b.lo || b.hi < a.lo);
}

inline bool interval_is_singleton(const Interval& a) {
    return a.lo == a.hi;
}

inline bool has_extreme(double lo, double hi, double target, double period) {
    double k1 = std::ceil((lo - target) / period);
    double k2 = std::floor((hi - target) / period);
    return k1 <= k2;
}

constexpr double kPi = 3.14159265358979323846;
constexpr double kHalfPi = kPi / 2.0;

inline Interval interval_sin(const Interval& x) {
    if (std::isinf(x.lo) || std::isinf(x.hi)) {
        return {-1.0, 1.0};
    }
    const double two_pi = 2.0 * kPi;
    if (x.hi - x.lo >= two_pi) {
        return {-1.0, 1.0};
    }
    double s_lo = std::sin(x.lo);
    double s_hi = std::sin(x.hi);
    double minv = std::min(s_lo, s_hi);
    double maxv = std::max(s_lo, s_hi);
    if (has_extreme(x.lo, x.hi, kHalfPi, two_pi)) maxv = 1.0;
    if (has_extreme(x.lo, x.hi, -kHalfPi, two_pi)) minv = -1.0;
    return {down(minv), up(maxv)};
}

inline Interval interval_cos(const Interval& x) {
    if (std::isinf(x.lo) || std::isinf(x.hi)) {
        return {-1.0, 1.0};
    }
    const double two_pi = 2.0 * kPi;
    if (x.hi - x.lo >= two_pi) {
        return {-1.0, 1.0};
    }
    double c_lo = std::cos(x.lo);
    double c_hi = std::cos(x.hi);
    double minv = std::min(c_lo, c_hi);
    double maxv = std::max(c_lo, c_hi);
    if (has_extreme(x.lo, x.hi, 0.0, two_pi)) maxv = 1.0;
    if (has_extreme(x.lo, x.hi, kPi, two_pi)) minv = -1.0;
    return {down(minv), up(maxv)};
}

inline Interval interval_tan(const Interval& x) {
    Interval s = interval_sin(x);
    Interval c = interval_cos(x);
    if (interval_contains_zero(c)) {
        return {-std::numeric_limits<double>::infinity(),
                std::numeric_limits<double>::infinity()};
    }
    return interval_div(s, c);
}

inline Interval interval_atan2(const Interval& y, const Interval& x) {
    if (interval_is_singleton(x) && interval_is_singleton(y)) {
        double v = std::atan2(y.lo, x.lo);
        return {down(v), up(v)};
    }
    double a1 = std::atan2(y.lo, x.lo);
    double a2 = std::atan2(y.lo, x.hi);
    double a3 = std::atan2(y.hi, x.lo);
    double a4 = std::atan2(y.hi, x.hi);
    double minv = std::min(std::min(a1, a2), std::min(a3, a4));
    double maxv = std::max(std::max(a1, a2), std::max(a3, a4));
    return {down(minv), up(maxv)};
}

inline Interval interval_pow_int(const Interval& a, int n) {
    if (n == 0) return {1.0, 1.0};
    if (n < 0) {
        Interval inv = interval_pow_int(a, -n);
        if (interval_contains_zero(inv)) return {-std::numeric_limits<double>::infinity(),
                                                  std::numeric_limits<double>::infinity()};
        return interval_div({1.0, 1.0}, inv);
    }
    if (n % 2 == 1) {
        double lo = std::pow(a.lo, n);
        double hi = std::pow(a.hi, n);
        return make_interval(lo, hi);
    }
    double lo = std::min(std::pow(a.lo, n), std::pow(a.hi, n));
    double hi = std::max(std::pow(a.lo, n), std::pow(a.hi, n));
    if (interval_contains_zero(a)) lo = 0.0;
    return {down(lo), up(hi)};
}

inline Interval interval_pow_rational(const Interval& a, int num, int den) {
    if (den == 0) return {-std::numeric_limits<double>::infinity(),
                          std::numeric_limits<double>::infinity()};
    if (num == 0) return {1.0, 1.0};
    bool odd_den = (den % 2) != 0;
    double lo = a.lo;
    double hi = a.hi;
    auto eval_point = [&](double x) {
        double ax = std::abs(x);
        double v = std::pow(ax, static_cast<double>(num) / den);
        if (odd_den && (num % 2 != 0) && x < 0.0) v = -v;
        return v;
    };
    if (!odd_den && hi < 0.0) {
        return {0.0, 0.0};
    }
    double minv = std::numeric_limits<double>::infinity();
    double maxv = -std::numeric_limits<double>::infinity();
    std::vector<double> samples = {lo, hi, 0.0};
    for (double s : samples) {
        if (!odd_den && s < 0.0) continue;
        if (s < lo || s > hi) continue;
        double v = eval_point(s);
        minv = std::min(minv, v);
        maxv = std::max(maxv, v);
    }
    if (minv == std::numeric_limits<double>::infinity()) {
        return {0.0, 0.0};
    }
    return {down(minv), up(maxv)};
}

struct BranchMap {
    std::vector<std::pair<int, int>> data;
};

inline void branch_normalize(BranchMap& b) {
    std::sort(b.data.begin(), b.data.end(),
              [](const auto& a, const auto& c) { return a.first < c.first; });
}

inline bool branch_merge(const BranchMap& a, const BranchMap& b, BranchMap& out) {
    out = a;
    for (const auto& kv : b.data) {
        auto it = std::find_if(out.data.begin(), out.data.end(),
                               [&](const auto& item) { return item.first == kv.first; });
        if (it != out.data.end()) {
            if (it->second != kv.second) return false;
        } else {
            out.data.push_back(kv);
        }
    }
    branch_normalize(out);
    return true;
}

inline bool branch_equal(const BranchMap& a, const BranchMap& b) {
    return a.data == b.data;
}

struct TInterval {
    Interval val;
    BoolRange def;
    BoolRange cont;
    BranchMap branch;
};

using IntervalSet = std::vector<TInterval>;

inline void simplify_intervals(IntervalSet& set) {
    IntervalSet filtered;
    filtered.reserve(set.size());
    for (auto& item : set) {
        if (!item.def.may_true) continue;
        branch_normalize(item.branch);
        filtered.push_back(item);
    }
    std::sort(filtered.begin(), filtered.end(),
              [](const TInterval& a, const TInterval& b) {
                  if (a.val.lo == b.val.lo) return a.val.hi < b.val.hi;
                  return a.val.lo < b.val.lo;
              });
    IntervalSet merged;
    for (const auto& item : filtered) {
        if (merged.empty()) {
            merged.push_back(item);
            continue;
        }
        TInterval& back = merged.back();
        if (branch_equal(back.branch, item.branch) &&
            back.def.may_false == item.def.may_false &&
            back.def.may_true == item.def.may_true &&
            back.cont.may_false == item.cont.may_false &&
            back.cont.may_true == item.cont.may_true &&
            interval_overlaps(back.val, item.val)) {
            back.val.lo = std::min(back.val.lo, item.val.lo);
            back.val.hi = std::max(back.val.hi, item.val.hi);
        } else {
            merged.push_back(item);
        }
    }
    set.swap(merged);
}

inline IntervalSet clamp_interval_set(IntervalSet set, std::size_t max_size) {
    if (set.size() <= max_size) return set;
    Interval union_val{std::numeric_limits<double>::infinity(),
                       -std::numeric_limits<double>::infinity()};
    BoolRange def{false, false};
    BoolRange cont{false, false};
    for (const auto& item : set) {
        union_val.lo = std::min(union_val.lo, item.val.lo);
        union_val.hi = std::max(union_val.hi, item.val.hi);
        def.may_false = def.may_false || item.def.may_false;
        def.may_true = def.may_true || item.def.may_true;
        cont.may_false = cont.may_false || item.cont.may_false;
        cont.may_true = cont.may_true || item.cont.may_true;
    }
    TInterval merged{union_val, def, cont, {}};
    IntervalSet out{merged};
    return out;
}
