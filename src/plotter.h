#pragma once

#include "expr.h"

#include "../pnglib/png.h"

#include <string>
#include <vector>

enum class RelOp { Eq, Lt, Le, Gt, Ge };

struct Relation {
    RelOp op;
    Expr expr;  // implicit relation: expr (op) 0
};

struct PlotConfig {
    int width = 512;
    int height = 512;
    double left = -2.0;
    double right = 2.0;
    double bottom = -2.0;
    double top = 2.0;
    int subpixel_depth = 4;
    int subpixel_samples = 4;
    std::size_t max_set_size = 256;
};

struct PixelBlock {
    int row;
    int col;
    int size;
};

inline int gcd_int(int a, int b) {
    while (b != 0) {
        int t = a % b;
        a = b;
        b = t;
    }
    return a;
}

inline int largest_power_of_two(int n) {
    int p = 1;
    while (p * 2 <= n) p *= 2;
    return p;
}

inline Box block_to_box(const PlotConfig& cfg, const PixelBlock& block) {
    double dx = (cfg.right - cfg.left) / static_cast<double>(cfg.width);
    double dy = (cfg.top - cfg.bottom) / static_cast<double>(cfg.height);
    double x0 = cfg.left + block.col * dx;
    double x1 = cfg.left + (block.col + block.size) * dx;
    double y1 = cfg.top - block.row * dy;
    double y0 = cfg.top - (block.row + block.size) * dy;
    return {make_interval(x0, x1), make_interval(y0, y1)};
}

inline BoolRange compare_interval_to_zero(const Interval& v, RelOp op) {
    switch (op) {
        case RelOp::Lt:
            if (v.hi < 0.0) return bool_true();
            if (v.lo >= 0.0) return bool_false();
            return bool_maybe();
        case RelOp::Le:
            if (v.hi <= 0.0) return bool_true();
            if (v.lo > 0.0) return bool_false();
            return bool_maybe();
        case RelOp::Gt:
            if (v.lo > 0.0) return bool_true();
            if (v.hi <= 0.0) return bool_false();
            return bool_maybe();
        case RelOp::Ge:
            if (v.lo >= 0.0) return bool_true();
            if (v.hi < 0.0) return bool_false();
            return bool_maybe();
        case RelOp::Eq:
        default:
            break;
    }
    return bool_maybe();
}

inline BoolRange eval_relation(const Relation& rel, const Box& box, std::size_t max_set_size) {
    EvalContext ctx;
    ctx.max_set_size = max_set_size;
    IntervalSet set = eval_node(rel.expr, box, ctx);
    bool possible_true = false;
    bool possible_false = false;
    bool any_defined = false;
    if (rel.op == RelOp::Eq) {
        for (const auto& item : set) {
            if (!item.def.may_true) {
                possible_false = true;
                continue;
            }
            any_defined = true;
            if (interval_is_singleton(item.val) && item.val.lo == 0.0) {
                possible_true = true;
            } else if (!interval_contains_zero(item.val)) {
                possible_false = true;
            } else {
                possible_true = true;
                possible_false = true;
            }
            if (item.def.may_false) possible_false = true;
        }
    } else {
        for (const auto& item : set) {
            if (!item.def.may_true) {
                possible_false = true;
                continue;
            }
            any_defined = true;
            BoolRange r = compare_interval_to_zero(item.val, rel.op);
            if (r.may_true) possible_true = true;
            if (r.may_false) possible_false = true;
            if (item.def.may_false) possible_false = true;
        }
    }
    if (!any_defined) possible_false = true;
    if (!possible_true) return bool_false();
    if (!possible_false) return bool_true();
    return bool_maybe();
}

inline bool expr_continuous(const Relation& rel, const Box& box, std::size_t max_set_size) {
    EvalContext ctx;
    ctx.max_set_size = max_set_size;
    IntervalSet set = eval_node(rel.expr, box, ctx);
    if (set.size() != 1) return false;
    return set[0].cont.is_true() && set[0].def.is_true();
}

inline bool point_definitely_zero(const Relation& rel, double x, double y, std::size_t max_set_size) {
    Box box{make_interval(x, x), make_interval(y, y)};
    EvalContext ctx;
    ctx.max_set_size = max_set_size;
    IntervalSet set = eval_node(rel.expr, box, ctx);
    for (const auto& item : set) {
        if (!item.def.is_true()) continue;
        if (interval_is_singleton(item.val) && item.val.lo == 0.0) return true;
    }
    return false;
}

inline int sign_at_point(const Relation& rel, double x, double y, std::size_t max_set_size) {
    Box box{make_interval(x, x), make_interval(y, y)};
    EvalContext ctx;
    ctx.max_set_size = max_set_size;
    IntervalSet set = eval_node(rel.expr, box, ctx);
    Interval v = interval_union(set);
    if (v.hi < 0.0) return -1;
    if (v.lo > 0.0) return 1;
    return 0;
}

inline bool subpixel_sign_change(const Relation& rel, const Box& box, int samples,
                                 std::size_t max_set_size) {
    if (samples < 1) samples = 1;
    bool has_pos = false;
    bool has_neg = false;
    for (int i = 0; i <= samples; ++i) {
        double tx = static_cast<double>(i) / samples;
        double x = box.x.lo + (box.x.hi - box.x.lo) * tx;
        for (int j = 0; j <= samples; ++j) {
            double ty = static_cast<double>(j) / samples;
            double y = box.y.lo + (box.y.hi - box.y.lo) * ty;
            if (point_definitely_zero(rel, x, y, max_set_size)) return true;
            int s = sign_at_point(rel, x, y, max_set_size);
            if (s > 0) has_pos = true;
            if (s < 0) has_neg = true;
            if (has_pos && has_neg) return true;
        }
    }
    return false;
}

inline bool subpixel_has_solution(const Relation& rel, const Box& box, int depth, int samples,
                                  std::size_t max_set_size) {
    BoolRange r = eval_relation(rel, box, max_set_size);
    if (r.is_true()) return true;
    if (r.is_false()) return false;
    if (rel.op != RelOp::Eq) return false;
    if (!expr_continuous(rel, box, max_set_size)) return false;
    if (subpixel_sign_change(rel, box, samples, max_set_size)) return true;
    if (depth == 0) return false;
    double xm = (box.x.lo + box.x.hi) * 0.5;
    double ym = (box.y.lo + box.y.hi) * 0.5;
    Box q1{make_interval(box.x.lo, xm), make_interval(ym, box.y.hi)};
    Box q2{make_interval(xm, box.x.hi), make_interval(ym, box.y.hi)};
    Box q3{make_interval(box.x.lo, xm), make_interval(box.y.lo, ym)};
    Box q4{make_interval(xm, box.x.hi), make_interval(box.y.lo, ym)};
    if (subpixel_has_solution(rel, q1, depth - 1, samples, max_set_size)) return true;
    if (subpixel_has_solution(rel, q2, depth - 1, samples, max_set_size)) return true;
    if (subpixel_has_solution(rel, q3, depth - 1, samples, max_set_size)) return true;
    if (subpixel_has_solution(rel, q4, depth - 1, samples, max_set_size)) return true;
    return false;
}

class Plotter {
public:
    Plotter(Relation rel, PlotConfig cfg) : rel_(std::move(rel)), cfg_(cfg) {}

    void render(const std::string& path) {
        png image(cfg_.height, cfg_.width);
        RGB red{255, 0, 0};
        RGB black{0, 0, 0};
        RGB white{255, 255, 255};
        for (int r = 0; r < cfg_.height; ++r) {
            for (int c = 0; c < cfg_.width; ++c) {
                image.setpix(r, c, red);
            }
        }

        int base = largest_power_of_two(gcd_int(cfg_.width, cfg_.height));
        std::vector<PixelBlock> blocks;
        for (int r = 0; r < cfg_.height; r += base) {
            for (int c = 0; c < cfg_.width; c += base) {
                blocks.push_back({r, c, base});
            }
        }

        std::vector<PixelBlock> next;
        std::vector<PixelBlock> unresolved;
        for (int size = base; size >= 1; size /= 2) {
            next.clear();
            for (const auto& block : blocks) {
                Box box = block_to_box(cfg_, block);
                BoolRange res = eval_relation(rel_, box, cfg_.max_set_size);
                if (res.is_true()) {
                    paint_block(image, block, black);
                } else if (res.is_false()) {
                    paint_block(image, block, white);
                } else if (block.size == 1) {
                    unresolved.push_back(block);
                } else {
                    int half = block.size / 2;
                    next.push_back({block.row, block.col, half});
                    next.push_back({block.row, block.col + half, half});
                    next.push_back({block.row + half, block.col, half});
                    next.push_back({block.row + half, block.col + half, half});
                }
            }
            blocks.swap(next);
        }

        if (cfg_.subpixel_depth > 0) {
            for (const auto& pix : unresolved) {
                Box box = block_to_box(cfg_, pix);
                if (subpixel_has_solution(rel_, box, cfg_.subpixel_depth,
                                          cfg_.subpixel_samples, cfg_.max_set_size)) {
                    paint_block(image, pix, black);
                }
            }
        }

        image.output(path.c_str());
    }

private:
    void paint_block(png& image, const PixelBlock& block, const RGB& color) {
        for (int r = block.row; r < block.row + block.size; ++r) {
            for (int c = block.col; c < block.col + block.size; ++c) {
                image.setpix(r, c, color);
            }
        }
    }

    Relation rel_;
    PlotConfig cfg_;
};
