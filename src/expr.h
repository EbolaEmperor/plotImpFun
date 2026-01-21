#pragma once

#include "interval.h"

#include <memory>
#include <unordered_map>

struct Box {
    Interval x;
    Interval y;
};

struct EvalContext {
    std::unordered_map<const void*, IntervalSet> cache;
    std::size_t max_set_size = 64;
};

class ExprNode {
public:
    ExprNode();
    virtual ~ExprNode() = default;
    virtual IntervalSet eval(const Box& box, EvalContext& ctx) const = 0;
    int id() const { return id_; }

private:
    int id_;
    static int next_id_;
};

inline ExprNode::ExprNode() : id_(next_id_++) {}
inline int ExprNode::next_id_ = 1;

class Expr {
public:
    Expr() = default;
    explicit Expr(std::shared_ptr<ExprNode> node) : node_(std::move(node)) {}
    const std::shared_ptr<ExprNode>& node() const { return node_; }

private:
    std::shared_ptr<ExprNode> node_;
};

inline IntervalSet eval_node(const Expr& expr, const Box& box, EvalContext& ctx) {
    if (!expr.node()) return {};
    auto it = ctx.cache.find(expr.node().get());
    if (it != ctx.cache.end()) return it->second;
    IntervalSet result = expr.node()->eval(box, ctx);
    simplify_intervals(result);
    result = clamp_interval_set(result, ctx.max_set_size);
    ctx.cache.emplace(expr.node().get(), result);
    return result;
}

inline BoolRange def_maybe(const BoolRange& def) {
    BoolRange out = def;
    out.may_false = true;
    return out;
}

class ConstNode final : public ExprNode {
public:
    explicit ConstNode(double v) : value_(v) {}
    IntervalSet eval(const Box&, EvalContext&) const override {
        TInterval out{{value_, value_}, bool_true(), bool_true(), {}};
        return {out};
    }

private:
    double value_;
};

class VarXNode final : public ExprNode {
public:
    IntervalSet eval(const Box& box, EvalContext&) const override {
        TInterval out{box.x, bool_true(), bool_true(), {}};
        return {out};
    }
};

class VarYNode final : public ExprNode {
public:
    IntervalSet eval(const Box& box, EvalContext&) const override {
        TInterval out{box.y, bool_true(), bool_true(), {}};
        return {out};
    }
};

class UnaryNode final : public ExprNode {
public:
    enum class Op { Neg, Abs, Sin, Cos, Tan, Sqrt, Log, Floor, Sgn };
    UnaryNode(Op op, Expr arg) : op_(op), arg_(std::move(arg)) {}

    IntervalSet eval(const Box& box, EvalContext& ctx) const override {
        IntervalSet in = eval_node(arg_, box, ctx);
        IntervalSet out;
        for (const auto& item : in) {
            TInterval res = item;
            res.branch = item.branch;
            switch (op_) {
                case Op::Neg:
                    res.val = interval_neg(item.val);
                    break;
                case Op::Abs:
                    res.val = interval_abs(item.val);
                    break;
                case Op::Sin:
                    res.val = interval_sin(item.val);
                    break;
                case Op::Cos:
                    res.val = interval_cos(item.val);
                    break;
                case Op::Tan: {
                    Interval c = interval_cos(item.val);
                    res.val = interval_tan(item.val);
                    if (interval_contains_zero(c)) {
                        res.def = def_maybe(res.def);
                        res.cont = bool_false();
                    }
                    break;
                }
                case Op::Sqrt:
                    if (item.val.hi < 0.0) {
                        res.def = bool_false();
                        res.cont = bool_false();
                        res.val = {0.0, 0.0};
                    } else if (item.val.lo >= 0.0) {
                        res.val = interval_sqrt(item.val);
                    } else {
                        res.val = interval_sqrt(item.val);
                        res.def = def_maybe(item.def);
                        res.cont = bool_false();
                    }
                    break;
                case Op::Log:
                    if (item.val.hi <= 0.0) {
                        res.def = bool_false();
                        res.cont = bool_false();
                        res.val = {0.0, 0.0};
                    } else if (item.val.lo > 0.0) {
                        res.val = interval_log(item.val);
                    } else {
                        res.val = interval_log(item.val);
                        res.def = def_maybe(item.def);
                        res.cont = bool_false();
                    }
                    break;
                case Op::Floor: {
                    int fa = static_cast<int>(std::floor(item.val.lo));
                    int fb = static_cast<int>(std::floor(item.val.hi));
                    if (fa == fb) {
                        res.val = {static_cast<double>(fa), static_cast<double>(fb)};
                    } else if (fb - fa == 1) {
                        BranchMap left_branch{{{id(), fa}}};
                        BranchMap right_branch{{{id(), fb}}};
                        TInterval left{{static_cast<double>(fa), static_cast<double>(fa)},
                                       def_maybe(item.def), bool_false(), left_branch};
                        TInterval right{{static_cast<double>(fb), static_cast<double>(fb)},
                                        def_maybe(item.def), bool_false(), right_branch};
                        out.push_back(left);
                        out.push_back(right);
                        continue;
                    } else {
                        res.val = {static_cast<double>(fa), static_cast<double>(fb)};
                        res.cont = bool_false();
                    }
                    break;
                }
                case Op::Sgn:
                    if (item.val.hi < 0.0) {
                        res.val = {-1.0, -1.0};
                    } else if (item.val.lo > 0.0) {
                        res.val = {1.0, 1.0};
                    } else if (item.val.lo == 0.0 && item.val.hi == 0.0) {
                        res.val = {0.0, 0.0};
                    } else {
                        res.val = {-1.0, 1.0};
                        res.cont = bool_false();
                    }
                    break;
            }
            out.push_back(res);
        }
        simplify_intervals(out);
        return clamp_interval_set(out, ctx.max_set_size);
    }

private:
    Op op_;
    Expr arg_;
};

class BinaryNode final : public ExprNode {
public:
    enum class Op { Add, Sub, Mul, Div, Min, Max };
    BinaryNode(Op op, Expr left, Expr right)
        : op_(op), left_(std::move(left)), right_(std::move(right)) {}

    IntervalSet eval(const Box& box, EvalContext& ctx) const override {
        IntervalSet left = eval_node(left_, box, ctx);
        IntervalSet right = eval_node(right_, box, ctx);
        IntervalSet out;
        for (const auto& a : left) {
            for (const auto& b : right) {
                BranchMap merged;
                if (!branch_merge(a.branch, b.branch, merged)) continue;
                TInterval res;
                res.branch = merged;
                res.def = bool_and(a.def, b.def);
                res.cont = bool_and(a.cont, b.cont);
                switch (op_) {
                    case Op::Add:
                        res.val = interval_add(a.val, b.val);
                        break;
                    case Op::Sub:
                        res.val = interval_sub(a.val, b.val);
                        break;
                    case Op::Mul:
                        res.val = interval_mul(a.val, b.val);
                        break;
                    case Op::Div:
                        res.val = interval_div(a.val, b.val);
                        if (interval_contains_zero(b.val)) {
                            res.def = def_maybe(res.def);
                            res.cont = bool_false();
                        }
                        break;
                    case Op::Min:
                        res.val = interval_min(a.val, b.val);
                        break;
                    case Op::Max:
                        res.val = interval_max(a.val, b.val);
                        break;
                }
                out.push_back(res);
            }
        }
        simplify_intervals(out);
        return clamp_interval_set(out, ctx.max_set_size);
    }

private:
    Op op_;
    Expr left_;
    Expr right_;
};

class Atan2Node final : public ExprNode {
public:
    Atan2Node(Expr y, Expr x) : y_(std::move(y)), x_(std::move(x)) {}
    IntervalSet eval(const Box& box, EvalContext& ctx) const override {
        IntervalSet yv = eval_node(y_, box, ctx);
        IntervalSet xv = eval_node(x_, box, ctx);
        IntervalSet out;
        for (const auto& a : yv) {
            for (const auto& b : xv) {
                BranchMap merged;
                if (!branch_merge(a.branch, b.branch, merged)) continue;
                TInterval res;
                res.branch = merged;
                res.def = bool_and(a.def, b.def);
                res.cont = bool_and(a.cont, b.cont);
                res.val = interval_atan2(a.val, b.val);
                out.push_back(res);
            }
        }
        simplify_intervals(out);
        return clamp_interval_set(out, ctx.max_set_size);
    }

private:
    Expr y_;
    Expr x_;
};

class PlusMinusNode final : public ExprNode {
public:
    PlusMinusNode(Expr left, Expr right) : left_(std::move(left)), right_(std::move(right)) {}
    IntervalSet eval(const Box& box, EvalContext& ctx) const override {
        IntervalSet left = eval_node(left_, box, ctx);
        IntervalSet right = eval_node(right_, box, ctx);
        IntervalSet out;
        for (const auto& a : left) {
            for (const auto& b : right) {
                BranchMap merged;
                if (!branch_merge(a.branch, b.branch, merged)) continue;

                BranchMap plus_choice;
                plus_choice.data.push_back({id(), 1});
                BranchMap plus_branch;
                if (branch_merge(merged, plus_choice, plus_branch)) {
                    TInterval res;
                    res.branch = plus_branch;
                    res.def = bool_and(a.def, b.def);
                    res.cont = bool_and(a.cont, b.cont);
                    res.val = interval_add(a.val, b.val);
                    out.push_back(res);
                }

                BranchMap minus_choice;
                minus_choice.data.push_back({id(), -1});
                BranchMap minus_branch;
                if (branch_merge(merged, minus_choice, minus_branch)) {
                    TInterval res;
                    res.branch = minus_branch;
                    res.def = bool_and(a.def, b.def);
                    res.cont = bool_and(a.cont, b.cont);
                    res.val = interval_sub(a.val, b.val);
                    out.push_back(res);
                }
            }
        }
        simplify_intervals(out);
        return clamp_interval_set(out, ctx.max_set_size);
    }

private:
    Expr left_;
    Expr right_;
};

class PowIntNode final : public ExprNode {
public:
    PowIntNode(Expr base, int exp) : base_(std::move(base)), exp_(exp) {}
    IntervalSet eval(const Box& box, EvalContext& ctx) const override {
        IntervalSet in = eval_node(base_, box, ctx);
        IntervalSet out;
        for (const auto& item : in) {
            TInterval res = item;
            res.val = interval_pow_int(item.val, exp_);
            out.push_back(res);
        }
        simplify_intervals(out);
        return clamp_interval_set(out, ctx.max_set_size);
    }

private:
    Expr base_;
    int exp_;
};

class PowRatNode final : public ExprNode {
public:
    PowRatNode(Expr base, int num, int den) : base_(std::move(base)), num_(num), den_(den) {}
    IntervalSet eval(const Box& box, EvalContext& ctx) const override {
        IntervalSet in = eval_node(base_, box, ctx);
        IntervalSet out;
        for (const auto& item : in) {
            TInterval res = item;
            bool odd_den = (den_ % 2) != 0;
            if (!odd_den && item.val.hi < 0.0) {
                res.def = bool_false();
                res.cont = bool_false();
                res.val = {0.0, 0.0};
            } else {
                if (!odd_den && item.val.lo < 0.0) {
                    res.def = def_maybe(res.def);
                    res.cont = bool_false();
                }
                res.val = interval_pow_rational(item.val, num_, den_);
            }
            out.push_back(res);
        }
        simplify_intervals(out);
        return clamp_interval_set(out, ctx.max_set_size);
    }

private:
    Expr base_;
    int num_;
    int den_;
};

inline Expr constant(double v) { return Expr(std::make_shared<ConstNode>(v)); }
inline Expr var_x() { return Expr(std::make_shared<VarXNode>()); }
inline Expr var_y() { return Expr(std::make_shared<VarYNode>()); }
inline Expr neg(const Expr& a) { return Expr(std::make_shared<UnaryNode>(UnaryNode::Op::Neg, a)); }
inline Expr abs(const Expr& a) { return Expr(std::make_shared<UnaryNode>(UnaryNode::Op::Abs, a)); }
inline Expr sin(const Expr& a) { return Expr(std::make_shared<UnaryNode>(UnaryNode::Op::Sin, a)); }
inline Expr cos(const Expr& a) { return Expr(std::make_shared<UnaryNode>(UnaryNode::Op::Cos, a)); }
inline Expr tan(const Expr& a) { return Expr(std::make_shared<UnaryNode>(UnaryNode::Op::Tan, a)); }
inline Expr sqrt(const Expr& a) { return Expr(std::make_shared<UnaryNode>(UnaryNode::Op::Sqrt, a)); }
inline Expr log(const Expr& a) { return Expr(std::make_shared<UnaryNode>(UnaryNode::Op::Log, a)); }
inline Expr floor(const Expr& a) { return Expr(std::make_shared<UnaryNode>(UnaryNode::Op::Floor, a)); }
inline Expr sgn(const Expr& a) { return Expr(std::make_shared<UnaryNode>(UnaryNode::Op::Sgn, a)); }
inline Expr add(const Expr& a, const Expr& b) { return Expr(std::make_shared<BinaryNode>(BinaryNode::Op::Add, a, b)); }
inline Expr sub(const Expr& a, const Expr& b) { return Expr(std::make_shared<BinaryNode>(BinaryNode::Op::Sub, a, b)); }
inline Expr mul(const Expr& a, const Expr& b) { return Expr(std::make_shared<BinaryNode>(BinaryNode::Op::Mul, a, b)); }
inline Expr div(const Expr& a, const Expr& b) { return Expr(std::make_shared<BinaryNode>(BinaryNode::Op::Div, a, b)); }
inline Expr min(const Expr& a, const Expr& b) { return Expr(std::make_shared<BinaryNode>(BinaryNode::Op::Min, a, b)); }
inline Expr max(const Expr& a, const Expr& b) { return Expr(std::make_shared<BinaryNode>(BinaryNode::Op::Max, a, b)); }
inline Expr powi(const Expr& a, int exp) { return Expr(std::make_shared<PowIntNode>(a, exp)); }
inline Expr powr(const Expr& a, int num, int den) { return Expr(std::make_shared<PowRatNode>(a, num, den)); }
inline Expr atan2_expr(const Expr& y, const Expr& x) { return Expr(std::make_shared<Atan2Node>(y, x)); }
inline Expr pm(const Expr& a, const Expr& b) { return Expr(std::make_shared<PlusMinusNode>(a, b)); }

inline Expr min3(const Expr& a, const Expr& b, const Expr& c) {
    return min(min(a, b), c);
}

inline Expr max3(const Expr& a, const Expr& b, const Expr& c) {
    return max(max(a, b), c);
}

inline Expr median3(const Expr& a, const Expr& b, const Expr& c) {
    Expr sum = add(add(a, b), c);
    return sub(sub(sum, min3(a, b, c)), max3(a, b, c));
}

inline Expr operator+(const Expr& a, const Expr& b) { return add(a, b); }
inline Expr operator-(const Expr& a, const Expr& b) { return sub(a, b); }
inline Expr operator*(const Expr& a, const Expr& b) { return mul(a, b); }
inline Expr operator/(const Expr& a, const Expr& b) { return div(a, b); }
inline Expr operator-(const Expr& a) { return neg(a); }

inline Interval interval_union(const IntervalSet& set) {
    Interval out{std::numeric_limits<double>::infinity(),
                 -std::numeric_limits<double>::infinity()};
    for (const auto& item : set) {
        out.lo = std::min(out.lo, item.val.lo);
        out.hi = std::max(out.hi, item.val.hi);
    }
    if (out.lo == std::numeric_limits<double>::infinity()) {
        return {0.0, 0.0};
    }
    return out;
}
